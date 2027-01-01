#include "Create_Rigid_Cuboid.hpp"
#include <Mlib/Geometry/Exceptions/Polygon_Edge_Exception.hpp>
#include <Mlib/Geometry/Exceptions/Triangle_Exception.hpp>
#include <Mlib/Geometry/Mesh/Animated_Colored_Vertex_Arrays.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array_Filter.hpp>
#include <Mlib/Geometry/Mesh/Save_Polygon_To_Obj.hpp>
#include <Mlib/Macro_Executor/Json_Macro_Arguments.hpp>
#include <Mlib/Misc/Argument_List.hpp>
#include <Mlib/Os/Env.hpp>
#include <Mlib/Physics/Collision/Collidable_Mode.hpp>
#include <Mlib/Physics/Physics_Engine/Limit_Sources.hpp>
#include <Mlib/Physics/Physics_Engine/Physics_Engine.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle_Flags.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Primitives.hpp>
#include <Mlib/Scene/Json_User_Function_Args.hpp>
#include <Mlib/Scene/Load_Scene_Funcs.hpp>
#include <Mlib/Scene_Graph/Containers/Scene.hpp>
#include <Mlib/Scene_Graph/Elements/Absolute_Movable_Setter.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <Mlib/Scene_Graph/Resources/Scene_Node_Resources.hpp>

using namespace Mlib;

namespace KnownArgs {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(node);
DECLARE_ARGUMENT(hitboxes);
DECLARE_ARGUMENT(mass);
DECLARE_ARGUMENT(size);
DECLARE_ARGUMENT(com);
DECLARE_ARGUMENT(v);
DECLARE_ARGUMENT(w);
DECLARE_ARGUMENT(I_rotation);
DECLARE_ARGUMENT(limit_sources);
DECLARE_ARGUMENT(collidable_mode);
DECLARE_ARGUMENT(name);
DECLARE_ARGUMENT(asset_id);
DECLARE_ARGUMENT(included_names);
DECLARE_ARGUMENT(excluded_names);
DECLARE_ARGUMENT(flags);
DECLARE_ARGUMENT(waiting_for_initial_kinematic_state);
DECLARE_ARGUMENT(waypoint_dy);
}

CreateRigidCuboid::CreateRigidCuboid(PhysicsScene& physics_scene)
    : LoadPhysicsSceneInstanceFunction{ physics_scene }
{}

void CreateRigidCuboid::execute(const LoadSceneJsonUserFunctionArgs& args) const
{
    args.arguments.validate(KnownArgs::options);

    (*this)(CreateRigidCuboidArgs{
        args.arguments.at<VariableAndHash<std::string>>(KnownArgs::node),
        args.arguments.at<std::string>(KnownArgs::name),
        args.arguments.at<std::string>(KnownArgs::asset_id),
        args.arguments.at<float>(KnownArgs::mass) * kg,
        args.arguments.at<EFixedArray<float, 3>>(KnownArgs::size) * meters,
        args.arguments.at<EFixedArray<float, 3>>(KnownArgs::com, fixed_zeros<float, 3>()) * meters,
        args.arguments.at<EFixedArray<float, 3>>(KnownArgs::v, fixed_zeros<float, 3>()) * kph,
        args.arguments.at<EFixedArray<float, 3>>(KnownArgs::w, fixed_zeros<float, 3>()) * rpm,
        args.arguments.at<EFixedArray<float, 3>>(KnownArgs::I_rotation, fixed_zeros<float, 3>()) * degrees,
        limit_sources_from_string(args.arguments.at<std::string>(KnownArgs::limit_sources)),
        scene_node_resources.get_geographic_mapping(VariableAndHash<std::string>{"world"}),
        rigid_body_vehicle_flags_from_string(args.arguments.at<std::string>(KnownArgs::flags, "none")),
        args.arguments.at<bool>(KnownArgs::waiting_for_initial_kinematic_state, false)
            ? RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_POSITION_OR_VELOCITY
            : RigidBodyVehicleFlagsLocal::NONE,
        CompressedScenePos::from_float_safe(args.arguments.at<ScenePos>(KnownArgs::waypoint_dy, 0.f) * meters),
        args.arguments.try_at_non_null(KnownArgs::hitboxes),
        ColoredVertexArrayFilter{
            .included_tags = PhysicsMaterial::ATTR_COLLIDE,
            .included_names = Mlib::compile_regex(args.arguments.at<std::string>(KnownArgs::included_names, "")),
            .excluded_names = Mlib::compile_regex(args.arguments.at<std::string>(KnownArgs::excluded_names, "$ ^"))},
        collidable_mode_from_string(args.arguments.at<std::string>(KnownArgs::collidable_mode))});
}

DanglingBaseClassRef<RigidBodyVehicle> CreateRigidCuboid::operator () (const CreateRigidCuboidArgs& args) const
{
    auto radius = std::sqrt(sum(squared(abs(args.size / 2.f))));
    auto pl = PenetrationLimitsFactory{
        physics_engine.config().max_penetration,
        radius,
        args.limit_sources};
    auto rb = rigid_cuboid(
        args.name,
        args.asset_id,
        args.mass,
        args.size,
        args.com,
        args.v,
        args.w,
        args.I_rotation,
        pl,
        args.geographic_coordinates);
    rb->flags_ = args.flags;
    rb->flags_local_ = args.flags_local;
    rb->set_waypoint_ofs(args.waypoint_dy);
    std::list<std::shared_ptr<ColoredVertexArray<float>>> s_hitboxes;
    std::list<std::shared_ptr<ColoredVertexArray<CompressedScenePos>>> d_hitboxes;
    std::list<TypedMesh<std::shared_ptr<IIntersectable>>> intersectables;
    if (args.hitboxes.has_value()) {
        {
            auto acva = scene_node_resources.get_arrays(
                *args.hitboxes,
                args.hitbox_filter);
            auto insert = [](auto& hitboxes, const auto& cvas){
                for (const auto& cva: cvas) {
                    hitboxes.push_back(cva);
                }
            };
            insert(s_hitboxes, acva->scvas);
            insert(d_hitboxes, acva->dcvas);
        }
        intersectables = scene_node_resources.get_intersectables(*args.hitboxes);
    }
    // 1. Set movable, which updates the transformation-matrix.
    AbsoluteMovableSetter ams{ scene, scene.get_node(args.node, CURRENT_SOURCE_LOCATION), args.node, std::move(rb), CURRENT_SOURCE_LOCATION };
    auto result = DanglingBaseClassRef<RigidBodyVehicle>{*ams.absolute_movable, CURRENT_SOURCE_LOCATION};
    // 2. Add to physics engine.
    try {
        physics_engine.rigid_bodies_.add_rigid_body(
            *ams.absolute_movable,
            s_hitboxes,
            d_hitboxes,
            intersectables,
            args.collidable_mode);
        ams.absolute_movable.release();
    } catch (const TriangleException<double>& e) {
        if (auto filename = try_getenv("RIGID_BODY_TRIANGLE_FILENAME"); filename.has_value()) {
            save_polygon_to_obj(*filename, {e.a, e.b, e.c});
        }
        throw std::runtime_error(e.str("Error", scene_node_resources.get_geographic_mapping(VariableAndHash<std::string>{"world"})));
    } catch (const PolygonEdgeException<double, 3>& e) {
        if (auto filename = try_getenv("RIGID_BODY_TRIANGLE_FILENAME"); filename.has_value()) {
            save_polygon_to_obj(*filename, e.poly);
        }
        throw std::runtime_error(e.str("Error", scene_node_resources.get_geographic_mapping(VariableAndHash<std::string>{"world"})));
    } catch (const PolygonEdgeException<double, 4>& e) {
        if (auto filename = try_getenv("RIGID_BODY_TRIANGLE_FILENAME"); filename.has_value()) {
            save_polygon_to_obj(*filename, e.poly);
        }
        throw std::runtime_error(e.str("Error", scene_node_resources.get_geographic_mapping(VariableAndHash<std::string>{"world"})));
    }
    return result;
}

namespace {

struct RegisterJsonUserFunction {
    RegisterJsonUserFunction() {
        LoadSceneFuncs::register_json_user_function(
            "rigid_cuboid",
            [](const LoadSceneJsonUserFunctionArgs& args)
            {
                CreateRigidCuboid(args.physics_scene()).execute(args);
            });
    }
} obj;

}
