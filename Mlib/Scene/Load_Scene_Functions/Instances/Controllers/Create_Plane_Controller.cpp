#include "Create_Plane_Controller.hpp"
#include <Mlib/Components/Rigid_Body_Vehicle.hpp>
#include <Mlib/Macro_Executor/Json_Macro_Arguments.hpp>
#include <Mlib/Misc/Argument_List.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle.hpp>
#include <Mlib/Physics/Vehicle_Controllers/Plane_Controllers/Plane_Controller.hpp>
#include <Mlib/Regex/Regex_Select.hpp>
#include <Mlib/Scene/Json_User_Function_Args.hpp>
#include <Mlib/Scene/Load_Scene_Funcs.hpp>
#include <Mlib/Scene_Graph/Containers/Scene.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>

using namespace Mlib;

namespace KnownArgs {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(node);
DECLARE_ARGUMENT(left_front_aileron_wing_ids);
DECLARE_ARGUMENT(right_front_aileron_wing_ids);
DECLARE_ARGUMENT(left_rear_aileron_wing_ids);
DECLARE_ARGUMENT(right_rear_aileron_wing_ids);
DECLARE_ARGUMENT(center_rudder_wing_ids);
DECLARE_ARGUMENT(left_rudder_wing_ids);
DECLARE_ARGUMENT(right_rudder_wing_ids);
DECLARE_ARGUMENT(left_flap_wing_ids);
DECLARE_ARGUMENT(right_flap_wing_ids);
}

CreatePlaneController::CreatePlaneController(PhysicsScene& physics_scene)
    : LoadPhysicsSceneInstanceFunction{ physics_scene }
{}

void CreatePlaneController::execute(const LoadSceneJsonUserFunctionArgs& args) {
    args.arguments.validate(KnownArgs::options);
    DanglingBaseClassRef<SceneNode> node = scene.get_node(args.arguments.at<VariableAndHash<std::string>>(KnownArgs::node), CURRENT_SOURCE_LOCATION);
    auto rb = get_rigid_body_vehicle(node.get(), CURRENT_SOURCE_LOCATION);
    if (rb->plane_controller_ != nullptr) {
        throw std::runtime_error("Plane controller already set");
    }
    auto left_front_aileron_wing_ids  = args.arguments.at<std::vector<size_t>>(KnownArgs::left_front_aileron_wing_ids);
    auto right_front_aileron_wing_ids = args.arguments.at<std::vector<size_t>>(KnownArgs::right_front_aileron_wing_ids);
    auto left_rear_aileron_wing_ids   = args.arguments.at<std::vector<size_t>>(KnownArgs::left_rear_aileron_wing_ids);
    auto right_rear_aileron_wing_ids  = args.arguments.at<std::vector<size_t>>(KnownArgs::right_rear_aileron_wing_ids);
    auto center_rudder_wing_ids       = args.arguments.at<std::vector<size_t>>(KnownArgs::center_rudder_wing_ids);
    auto left_rudder_wing_ids         = args.arguments.at<std::vector<size_t>>(KnownArgs::left_rudder_wing_ids);
    auto right_rudder_wing_ids        = args.arguments.at<std::vector<size_t>>(KnownArgs::right_rudder_wing_ids);
    auto left_flap_wing_ids           = args.arguments.at<std::vector<size_t>>(KnownArgs::left_flap_wing_ids);
    auto right_flap_wing_ids          = args.arguments.at<std::vector<size_t>>(KnownArgs::right_flap_wing_ids);

    rb->plane_controller_ = std::make_unique<PlaneController>(
        rb,
        left_front_aileron_wing_ids,
        right_front_aileron_wing_ids,
        left_rear_aileron_wing_ids,
        right_rear_aileron_wing_ids,
        center_rudder_wing_ids,
        left_rudder_wing_ids,
        right_rudder_wing_ids,
        left_flap_wing_ids,
        right_flap_wing_ids);
    rb->plane_controller_->calibrate();
}

namespace {

struct RegisterJsonUserFunction {
    RegisterJsonUserFunction() {
        LoadSceneFuncs::register_json_user_function(
            "create_plane_controller",
            [](const LoadSceneJsonUserFunctionArgs& args)
            {
                CreatePlaneController{args.physics_scene()}.execute(args);
            });
    }
} obj;

}
