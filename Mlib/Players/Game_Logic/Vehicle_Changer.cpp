#include "Vehicle_Changer.hpp"
#include <Mlib/Components/Rigid_Body_Vehicle.hpp>
#include <Mlib/Math/Fixed_Rodrigues.hpp>
#include <Mlib/Os/Threads/Throwing_Lock_Guard.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle_Flags_Local.hpp>
#include <Mlib/Players/Advance_Times/Player.hpp>
#include <Mlib/Players/Containers/Vehicle_Spawners.hpp>
#include <Mlib/Players/Scene_Vehicle/Externals_Mode.hpp>
#include <Mlib/Players/Scene_Vehicle/Scene_Vehicle.hpp>
#include <Mlib/Players/Scene_Vehicle/Vehicle_Spawner.hpp>
#include <Mlib/Scene_Config/Physics_Engine_Config.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Time.hpp>
#include <Mlib/Scene_Graph/Spawn_Arguments.hpp>
#include <stdexcept>

using namespace Mlib;

VehicleChanger::VehicleChanger(
    VehicleSpawners& vehicle_spawners,
    SafeAtomicRecursiveSharedMutex& delete_node_mutex)
    : vehicle_spawners_{ vehicle_spawners }
    , delete_node_mutex_{ delete_node_mutex }
{}

bool VehicleChanger::change_vehicle(
    VehicleSpawner& s,
    const PhysicsEngineConfig& cfg,
    std::chrono::steady_clock::time_point time)
{
    if (!s.has_player()) {
        return false;
    }
    auto p = s.get_player();
    auto next_vehicle = p->next_scene_vehicle();
    if (next_vehicle == nullptr) {
        return false;
    }
    if (!p->has_scene_vehicle()) {
        return false;
    }
    if (next_vehicle->get_primary_scene_vehicle()->scene_node().ptr() == p->scene_node().ptr()) {
        throw std::runtime_error("Next scene node equals current node");
    }
    auto next_rb = get_rigid_body_vehicle(
        next_vehicle->get_primary_scene_vehicle()->scene_node().get(),
        CURRENT_SOURCE_LOCATION);
    auto other_player = next_rb->drivers_.try_get(p->next_seat());
    if (other_player == nullptr) {
        return enter_vehicle(s, *next_vehicle.get(), cfg, time);
    }
    return false;
    // } else {
    //     auto* other_driver = dynamic_cast<Player*>(other_player);
    //     if (other_driver == nullptr) {
    //         throw std::runtime_error("Next vehicle's driver is not a player");
    //     }
    //     swap_vehicles(p.get(), *other_driver);
    // }
}

void VehicleChanger::change_vehicles(
    const PhysicsEngineConfig& cfg,
    std::chrono::steady_clock::time_point time)
{
    ThrowingLockGuard delete_lock{delete_node_mutex_};
    for (const auto& [_, s] : vehicle_spawners_.spawners()) {
        change_vehicle(*s, cfg, time);
    }
}

void VehicleChanger::swap_vehicles(Player& a, Player& b) {
    ExternalsMode b_ec_old = b.externals_mode();
    ExternalsMode a_ec_old = a.externals_mode();
    InternalsMode b_seat_old = b.internals_mode();
    InternalsMode a_seat_old = a.internals_mode();

    auto b_spawner = b.vehicle_spawner();
    auto a_spawner = a.vehicle_spawner();

    b.reset_node();
    a.reset_node();

    b.set_vehicle_spawner(a_spawner.get(), b.next_seat());
    a.set_vehicle_spawner(b_spawner.get(), a.next_seat());

    if (a_ec_old != ExternalsMode::NONE) {
        a.create_vehicle_externals(a_ec_old);
    }
    if (!a_seat_old.seat.empty()) {
        a.create_vehicle_internals(a_seat_old);
    }
    a.create_gun_externals();

    if (b_ec_old != ExternalsMode::NONE) {
        b.create_vehicle_externals(b_ec_old);
    }
    if (!b_seat_old.seat.empty()) {
        b.create_vehicle_internals(b_seat_old);
    }
    b.create_gun_externals();
}

bool VehicleChanger::enter_vehicle(
    VehicleSpawner& a,
    VehicleSpawner& b,
    const PhysicsEngineConfig& cfg,
    std::chrono::steady_clock::time_point time)
{
    if (!a.has_player()) {
        throw std::runtime_error("Vehicle spawner has no player");
    }
    auto b_rb = b.get_primary_scene_vehicle()->rb();
    if (b_rb->is_avatar() && (&a.get_primary_scene_vehicle().get() != &b.get_primary_scene_vehicle().get())) {
        throw std::runtime_error("Can only enter the initial avatar");
    }
    auto ap = a.get_player();
    if (&ap->vehicle().get() == &b.get_primary_scene_vehicle().get()) {
        throw std::runtime_error("Entering the same vehicle");
    }
    auto a_rb_old = ap->rigid_body();
    if (b_rb->is_activated_avatar()) {
        throw std::runtime_error("Destination avatar is not deactivated: \"" + b_rb->name() + '"');
    }
    if (b_rb->is_deactivated_avatar()) {
        if (std::isnan(a_rb_old->door_distance_)) {
            throw std::runtime_error("Door distance not set: \"" + a_rb_old->name() + '"');
        }
        auto a_trafo = a_rb_old->rbp_.abs_transformation();
        FixedArray<float, 3> a_dir = (std::abs(a_trafo.R(0, 1)) > 0.9f)
            ? a_trafo.R.column(2)
            : a_trafo.R.column(0);
        a_dir(1) = 0.f;
        a_dir /= std::sqrt(sum(squared(a_dir)));
        // Subtract PI/2 because we want to set the angle in z-direction,
        // while the angle computed by atan2 is measured along the x-direction.
        float angle = std::atan2(-a_dir(2), a_dir(0)) - float(M_PI / 2.);
        auto b_new_trafo = TransformationMatrix<SceneDir, ScenePos, 3>{
            tait_bryan_angles_2_matrix(FixedArray<float, 3>{0.f, angle, 0.f}),
            a_trafo.t + (a_rb_old->door_distance_ * a_dir).casted<ScenePos>()};
        auto zero = (CompressedScenePos)0.f;
        auto swept_aabb = AxisAlignedBoundingBox<CompressedScenePos, 3>::from_min_max(
            { zero, zero, zero },
            { zero, zero, (CompressedScenePos)a_rb_old->door_distance_ });
        if (!b.try_spawn({b_new_trafo.casted<SceneDir, CompressedScenePos>(), swept_aabb, &a_rb_old.get(), PositionValidity::VALID, SpawnAction::DRY_RUN})) {
            return false;
        }
        if (a_rb_old->passengers_.erase(a.get_primary_scene_vehicle()->rb().ptr()) != 1) {
            throw std::runtime_error(
                "Could not find passenger to be deleted. Vehicle: \"" + a_rb_old->name() +
                "\". Passenger: \"" + a.get_primary_scene_vehicle()->rb()->name() + '"');
        }
        b_rb->rbp_.set_pose(b_new_trafo.R, b_new_trafo.t, 1.f, CURRENT_SOURCE_LOCATION);
        b_rb->rbp_.set_v_com(fixed_zeros<float, 3>(), cfg.dt_min(), 1.f, CURRENT_SOURCE_LOCATION);
        b_rb->rbp_.set_w(fixed_zeros<float, 3>(), cfg.dt_min(), 1.f, CURRENT_SOURCE_LOCATION);
        b.get_primary_scene_vehicle()->scene_node()->set_absolute_pose(
            b_new_trafo.t,
            matrix_2_tait_bryan_angles(b_new_trafo.R),
            1.f,
            SceneTime::initial(time));
        b_rb->activate_avatar();
        b_rb->flags_local_ &= ~RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_POSITION_OR_VELOCITY;
        a_rb_old->park_vehicle();
    } else {
        a_rb_old->deactivate_avatar();
    }
    ExternalsMode a_em_old = ap->externals_mode();
    ap->reset_node();
    ap->set_vehicle_spawner(b, ap->next_seat());
    ap->create_vehicle_externals(a_em_old);
    ap->create_vehicle_internals(ap->internals_mode());
    ap->create_gun_externals();
    ap->rigid_body()->unpark_vehicle();
    ap->rigid_body()->calibrate_controllers();
    ap->single_waypoint().notify_spawn();
    if (!ap->rigid_body()->is_avatar()) {
        if (!ap->rigid_body()->passengers_.try_emplace(
            a.get_primary_scene_vehicle()->rb().set_loc(CURRENT_SOURCE_LOCATION).ptr(),
            CURRENT_SOURCE_LOCATION).second)
        {
            throw std::runtime_error(
                "Passenger already exists. Vehicle: \"" + ap->rigid_body()->name() +
                "\". Passenger: \"" + a.get_primary_scene_vehicle()->rb()->name() + '"');
        }
    }
    return true;
}
