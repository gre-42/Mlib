#include "Spawner_Set_Spawn_Infos.hpp"
#include <Mlib/Macro_Executor/Json_Macro_Arguments.hpp>
#include <Mlib/Misc/Argument_List.hpp>
#include <Mlib/Players/Containers/Vehicle_Spawners.hpp>
#include <Mlib/Players/Scene_Vehicle/Vehicle_Spawner.hpp>
#include <Mlib/Scene/Json_User_Function_Args.hpp>
#include <Mlib/Scene/Load_Scene_Funcs.hpp>

using namespace Mlib;

namespace KnownArgs {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(name);
DECLARE_ARGUMENT(is_parking);
DECLARE_ARGUMENT(is_pedestrian);
}

SpawnerSetSpawnInfos::SpawnerSetSpawnInfos(PhysicsScene& physics_scene)
    : LoadPhysicsSceneInstanceFunction{ physics_scene }
{}

void SpawnerSetSpawnInfos::execute(const LoadSceneJsonUserFunctionArgs& args) {
    args.arguments.validate(KnownArgs::options);
    auto name = args.arguments.at<VariableAndHash<std::string>>(KnownArgs::name);
    vehicle_spawners.get(name).set_spawn_infos(
        args.arguments.at<bool>(KnownArgs::is_parking),
        args.arguments.at<bool>(KnownArgs::is_pedestrian));

}

namespace {

struct RegisterJsonUserFunction {
    RegisterJsonUserFunction() {
        LoadSceneFuncs::register_json_user_function(
            "set_spawn_infos",
            [](const LoadSceneJsonUserFunctionArgs& args)
            {
                SpawnerSetSpawnInfos{args.physics_scene()}.execute(args);
            });
    }
} obj;

}
