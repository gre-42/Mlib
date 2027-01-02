#include "Physics_Engine.hpp"
#include <Mlib/Geometry/Primitives/Intersectors/Intersection_Info.hpp>
#include <Mlib/Memory/Destruction_Functions_Removeal_Tokens_Ref.hpp>
#include <Mlib/Physics/Actuators/Engine_Power_Intent.hpp>
#include <Mlib/Physics/Actuators/Rigid_Body_Engine.hpp>
#include <Mlib/Physics/Collision/Grind_Info.hpp>
#include <Mlib/Physics/Collision/Record/Collision_History.hpp>
#include <Mlib/Physics/Collision/Record/Intersection_Scene.hpp>
#include <Mlib/Physics/Collision/Resolve/Constraints.hpp>
#include <Mlib/Physics/Interfaces/IAdvance_Time.hpp>
#include <Mlib/Physics/Interfaces/IControllable.hpp>
#include <Mlib/Physics/Interfaces/IExternal_Force_Provider.hpp>
#include <Mlib/Physics/Physics_Engine/Colliders/Collide_Concave_Triangles.hpp>
#include <Mlib/Physics/Physics_Engine/Colliders/Collide_Grind_Infos.hpp>
#include <Mlib/Physics/Physics_Engine/Colliders/Collide_Raycast_Intersections.hpp>
#include <Mlib/Physics/Physics_Engine/Colliders/Collide_With_Movables.hpp>
#include <Mlib/Physics/Physics_Engine/Colliders/Collide_With_Terrain.hpp>
#include <Mlib/Physics/Physics_Engine/Physics_Phase.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle.hpp>
#include <Mlib/Physics/Smoke_Generation/Contact_Smoke_Generator.hpp>
#include <Mlib/Scene_Graph/Interfaces/ITrail_Renderer.hpp>
#include <Mlib/Testing/Assert.hpp>
#include <stdexcept>

using namespace Mlib;

PhysicsEngine::PhysicsEngine(
    const PhysicsEngineConfig& cfg,
    std::optional<RemoteRole> remote_role)
    : rigid_bodies_{ cfg, remote_role }
    , collision_query_{ *this }
    , collision_direction_{ CollisionDirection::FORWARD }
    , surface_contact_db_{ nullptr }
    , contact_smoke_generator_{ nullptr }
    , trail_renderer_{ nullptr }
    , cfg_{ cfg, CURRENT_SOURCE_LOCATION }
{}

PhysicsEngine::~PhysicsEngine() = default;

void PhysicsEngine::compute_transformed_objects(const PhysicsPhase* phase) {
    rigid_bodies_.transformed_objects_.remove_if([](const RigidBodyAndIntersectableMeshes& rbtm){
        return (rbtm.rigid_body->mass() != INFINITY);
    });
    for (auto& o : rigid_bodies_.objects_) {
        if ((o.rigid_body->mass() == INFINITY) ||
            o.rigid_body->is_deactivated() ||
            !o.has_meshes())
        {
            continue;
        }
        if ((phase != nullptr) &&
            (phase->group.penetration_class != PenetrationClass::BULLET_LINE) &&
             !phase->group.rigid_bodies.contains(&o.rigid_body->rbp_))
        {
            continue;
        }
        rigid_bodies_.transform_object_and_add(o);
    }
}

void PhysicsEngine::collide(
    const StaticWorld& world,
    std::list<Beacon>* beacons,
    const PhysicsPhase& phase,
    BaseLog* base_log)
{
    rigid_bodies_.notify_colliding_start();
    for (const auto& o : rigid_bodies_.objects()) {
        o.rigid_body->reset_forces(phase);
    }
    for (const auto& co : controllables_) {
        co->notify_reset(cfg_.get(), phase);
    }
    std::list<std::unique_ptr<IContactInfo>> contact_infos;
    permanent_contacts_.extend_contact_infos(cfg_.get(), phase, contact_infos);
    std::unordered_map<OrderableFixedArray<CompressedScenePos, 2, 3>, IntersectionSceneAndContact> raycast_intersections;
    std::unordered_map<RigidBodyVehicle*, std::list<IntersectionSceneAndContact>> concave_t0_intersections;
    std::unordered_map<RigidBodyVehicle*, GrindInfo> grind_infos;
    std::unordered_map<RigidBodyVehicle*, std::list<FixedArray<ScenePos, 3>>> ridge_intersection_points;
    if (surface_contact_db_ == nullptr) {
        throw std::runtime_error("surface_contact_db not set");
    }
    if (contact_smoke_generator_ == nullptr) {
        throw std::runtime_error("contact_smoke_generator not set");
    }
    if (trail_renderer_ == nullptr) {
        throw std::runtime_error("trail_renderer not set");
    }
    CollisionHistory history{
        .cfg = cfg_.get(),
        .phase = phase,
        .world = world,
        .surface_contact_db = *surface_contact_db_,
        .csg = *contact_smoke_generator_,
        .tr = *trail_renderer_,
        .beacons = beacons,
        .contact_infos = contact_infos,
        .raycast_intersections = raycast_intersections,
        .concave_t0_intersections = concave_t0_intersections,
        .grind_infos = grind_infos,
        .base_log = base_log
    };
    for (const auto& efp : external_force_providers_) {
        efp->increment_external_forces(cfg_.get(), phase, world);
    }
    for (const auto& o : rigid_bodies_.objects()) {
        o.rigid_body->collide_with_air(history);
    }
    collision_direction_ = (collision_direction_ == CollisionDirection::FORWARD)
        ? CollisionDirection::BACKWARD
        : CollisionDirection::FORWARD;
    if (phase.group.penetration_class != PenetrationClass::NONE) {
        collide_with_movables(
            collision_direction_,
            rigid_bodies_,
            history);
        collide_with_terrain(
            rigid_bodies_,
            history);
    }
    // Handling rays before grind_infos so new grind_infos can be created
    // by rays also.
    collide_raycast_intersections(raycast_intersections);
    collide_grind_infos(cfg_.get(), phase, world, contact_infos, grind_infos);
    collide_concave_triangles(cfg_.get(), concave_t0_intersections, ridge_intersection_points);
    solve_contacts(contact_infos, cfg_->dt_substeps(phase));
    for (const auto& o : rigid_bodies_.objects()) {
        o.rigid_body->finalize_collisions(history);
    }
    rigid_bodies_.notify_colliding_end();
}

void PhysicsEngine::move_rigid_bodies(
    const StaticWorld& world,
    std::list<Beacon>* beacons,
    const PhysicsPhase& phase)
{
    for (const auto& rbm : rigid_bodies_.objects_) {
        if (rbm.rigid_body->is_deactivated() ||
            rbm.rigid_body->is_in_collision_error_state())
        {
            continue;
        }
        auto& rb = rbm.rigid_body;
        assert_true(rb->mass() != INFINITY);
        rb->advance_time(cfg_.get(), world, beacons, phase);
        if (contact_smoke_generator_ == nullptr) {
            throw std::runtime_error("contact_smoke_generator not set");
        }
        contact_smoke_generator_->advance_time(rb.get(), cfg_.get(), phase);
    }
}

void PhysicsEngine::move_particles(const StaticWorld& world)
{
    if (trail_renderer_ != nullptr) {
        trail_renderer_->move(cfg_->dt, world);
    }
}

void PhysicsEngine::move_advance_times(const StaticWorld& world) {
    advance_times_.advance_time(cfg_->dt, world);
}

void PhysicsEngine::burn_in(
    const StaticWorld& world,
    float duration)
{
    for (const auto& o : rigid_bodies_.objects_) {
        if (o.rigid_body->is_deactivated_avatar()) {
            continue;
        }
        if (o.rigid_body->is_waiting_for_initial_position_or_velocity()) {
            throw std::runtime_error("Attempt to burn-in rigidy body waiting for its initial position or velocity");
        }
        if (o.rigid_body->is_in_collision_error_state()) {
            throw std::runtime_error("Attempt to burn-in rigidy body that is in collision error");
        }
        for (auto& [_, e] : o.rigid_body->engines_) {
            e.set_surface_power(EnginePowerIntent{
                .state = EngineState::OFF,
                .surface_power = NAN});
        }
    }
    for (float time = 0; time < duration; time += cfg_->dt) {
        for (const auto& g : rigid_bodies_.collision_groups()) {
            for (size_t i = 0; i < g.nsubsteps; ++i) {
                auto phase = PhysicsPhase{
                    .burn_in = true,
                    .substep = i,
                    .group = g
                };
                compute_transformed_objects(&phase);
                collide(
                    world,
                    nullptr,                            // beacons
                    phase,
                    nullptr);                           // base_log
                if (time < duration / 2) {
                    for (const auto& o : rigid_bodies_.objects_) {
                        if (o.rigid_body->is_deactivated_avatar()) {
                            continue;
                        }
                        if (o.rigid_body->is_waiting_for_initial_position_or_velocity()) {
                            throw std::runtime_error("Attempt to burn-in rigidy body waiting for its initial position or velocity");
                        }
                        o.rigid_body->rbp_.set_w(fixed_zeros<float, 3>(), cfg_->dt_substeps(phase), 1.f, CURRENT_SOURCE_LOCATION);
                    }
                }
                move_rigid_bodies(
                    world,
                    nullptr,  // nullptr=beacons
                    phase);
            }
        }
    }
    compute_transformed_objects(nullptr);
}

void PhysicsEngine::set_surface_contact_db(SurfaceContactDb& surface_contact_db) {
    if (surface_contact_db_ != nullptr) {
        throw std::runtime_error("Surface contact DB already set");
    }
    surface_contact_db_ = &surface_contact_db;
}

void PhysicsEngine::set_contact_smoke_generator(ContactSmokeGenerator& contact_smoke_generator) {
    if (contact_smoke_generator_ != nullptr) {
        throw std::runtime_error("Contact smoke generator already set");
    }
    contact_smoke_generator_ = &contact_smoke_generator;
}

void PhysicsEngine::set_trail_renderer(ITrailRenderer& trail_renderer) {
    if (trail_renderer_ != nullptr) {
        throw std::runtime_error("Trail renderer already set");
    }
    trail_renderer_ = &trail_renderer;
}

void PhysicsEngine::add_external_force_provider(IExternalForceProvider& efp)
{
    external_force_providers_.push_back(&efp);
}

void PhysicsEngine::remove_external_force_provider(IExternalForceProvider& efp) {
    if (external_force_providers_.remove_if([&efp](const auto* e){ return e == &efp; }) != 1) {
        verbose_abort("Could not remove exactly one external force provider");
    }
}

void PhysicsEngine::add_controllable(IControllable& co)
{
    if (!controllables_.insert(&co).second) {
        throw std::runtime_error("IControllable already added");
    }
}

void PhysicsEngine::remove_controllable(IControllable& co) {
    if (controllables_.erase(&co) != 1) {
        throw std::runtime_error("IControllable does not exist");
    }
}
