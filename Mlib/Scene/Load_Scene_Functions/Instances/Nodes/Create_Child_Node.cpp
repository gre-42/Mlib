#include "Create_Child_Node.hpp"
#include <Mlib/Macro_Executor/Json_Macro_Arguments.hpp>
#include <Mlib/Math/Fixed_Rodrigues.hpp>
#include <Mlib/Math/Transformation/Transformation_Matrix_Json.hpp>
#include <Mlib/Misc/Argument_List.hpp>
#include <Mlib/Physics/Units.hpp>
#include <Mlib/Regex/Regex_Select.hpp>
#include <Mlib/Scene/Json_User_Function_Args.hpp>
#include <Mlib/Scene/Load_Scene_Funcs.hpp>
#include <Mlib/Scene_Graph/Containers/Scene.hpp>
#include <Mlib/Scene_Graph/Elements/Make_Scene_Node.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <Mlib/Scene_Graph/Instances/Dynamic_World.hpp>
#include <stdexcept>

using namespace Mlib;

namespace KnownArgs {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(type);
DECLARE_ARGUMENT(parent);
DECLARE_ARGUMENT(name);
DECLARE_ARGUMENT(position);
DECLARE_ARGUMENT(rotation);
DECLARE_ARGUMENT(scale);
DECLARE_ARGUMENT(interpolation);
DECLARE_ARGUMENT(model);
DECLARE_ARGUMENT(view);
}

CreateChildNode::CreateChildNode(PhysicsScene& physics_scene)
    : LoadPhysicsSceneInstanceFunction{ physics_scene }
{}

void CreateChildNode::execute(const LoadSceneJsonUserFunctionArgs& args) const
{
    args.arguments.validate(KnownArgs::options);
    FixedArray<ScenePos, 3> position = uninitialized;
    EFixedArray<SceneDir, 3> rotation = uninitialized;
    SceneDir scale;
    if (auto t = args.arguments.try_at(KnownArgs::model); t.has_value()) {
        auto trafo = transformation_matrix_from_json<SceneDir, ScenePos, 3>(*t);
        position = trafo.t;
        rotation = matrix_2_tait_bryan_angles(trafo.R);
        scale = trafo.get_scale();
    } else if (auto t = args.arguments.try_at(KnownArgs::view); t.has_value()) {
        auto trafo = transformation_matrix_from_json<SceneDir, ScenePos, 3>(*t).inverted_scaled();
        position = trafo.t;
        rotation = matrix_2_tait_bryan_angles(trafo.R);
        scale = trafo.get_scale();
    } else {
        position = args.arguments.at<EFixedArray<ScenePos, 3>>(KnownArgs::position, fixed_zeros<ScenePos, 3>());
        rotation = args.arguments.at<EFixedArray<SceneDir, 3>>(KnownArgs::rotation, fixed_zeros<SceneDir, 3>()) * degrees;
        scale = args.arguments.at<SceneDir>(KnownArgs::scale, 1.f);
    }
    (*this)(
        args.arguments.at<std::string>(KnownArgs::type),
        args.arguments.at<VariableAndHash<std::string>>(KnownArgs::parent),
        args.arguments.at<VariableAndHash<std::string>>(KnownArgs::name),
        position,
        rotation,
        scale,
        pose_interpolation_mode_from_string(args.arguments.at<std::string>(KnownArgs::interpolation, "enabled")));
}

void CreateChildNode::operator () (
    const std::string& type,
    const VariableAndHash<std::string>& parent,
    const VariableAndHash<std::string>& name,
    const FixedArray<ScenePos, 3>& position,
    const FixedArray<float, 3>& rotation,
    float scale,
    PoseInterpolationMode interpolation) const
{
    auto node = make_unique_scene_node(
        position,
        rotation,
        scale,
        dynamic_world.try_get_time(),
        interpolation);
    DanglingBaseClassRef<SceneNode> nparent = scene.get_node(parent, CURRENT_SOURCE_LOCATION);
    auto node_ref = node.ref(CURRENT_SOURCE_LOCATION);
    auto local_name = VariableAndHash<std::string>{*name + scene.get_temporary_instance_suffix()};
    if (type == "aggregate") {
        nparent->add_aggregate_child(local_name, std::move(node), name);
    } else if (type == "instances") {
        nparent->add_instances_child(local_name, std::move(node), name);
    } else if (type == "dynamic") {
        nparent->add_child(local_name, std::move(node), name);
    } else {
        throw std::runtime_error("Unknown non-root node type: " + type);
    }
    scene.register_node(name, node_ref);
}

namespace {

struct RegisterJsonUserFunction {
    RegisterJsonUserFunction() {
        LoadSceneFuncs::register_json_user_function(
            "child_node_instance",
            [](const LoadSceneJsonUserFunctionArgs& args)
            {
                CreateChildNode(args.physics_scene()).execute(args);
            });
    }
} obj;

}
