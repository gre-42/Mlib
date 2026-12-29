#include "Late_Join_Player_Factory.hpp"
#include <Mlib/Iterator/Enumerate.hpp>
#include <Mlib/Json/Misc.hpp>
#include <Mlib/Macro_Executor/Asset_Group_Replacement_Parameters.hpp>
#include <Mlib/Macro_Executor/Asset_References.hpp>
#include <Mlib/Macro_Executor/Macro_Keys.hpp>
#include <Mlib/Macro_Executor/Macro_Line_Executor.hpp>
#include <Mlib/Macro_Executor/Replacement_Parameter.hpp>
#include <Mlib/Math/Fixed_Math.hpp>
#include <Mlib/Misc/Argument_List.hpp>
#include <Mlib/Players/Containers/Players.hpp>
#include <Mlib/Players/Containers/Remote_Sites.hpp>
#include <Mlib/Regex/Regex_Select.hpp>
#include <Mlib/Scene/Json_User_Function_Args.hpp>
#include <Mlib/Scene/Load_Scene_Funcs.hpp>
#include <Mlib/Scene/Remote/Remote_Config.hpp>
#include <Mlib/Strings/Join_Arguments.hpp>
#include <fstream>
#include <stdexcept>

using namespace Mlib;

namespace ToplevelKeys {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(prototypes);
DECLARE_ARGUMENT(players);
DECLARE_ARGUMENT(teams);
DECLARE_ARGUMENT(library);
}

namespace PlayerKeys {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(required);
DECLARE_ARGUMENT(inherits_from);
DECLARE_ARGUMENT(name);
DECLARE_ARGUMENT(team);
DECLARE_ARGUMENT(skills);
DECLARE_ARGUMENT(controller);
DECLARE_ARGUMENT(spawn);
DECLARE_ARGUMENT(player_role);
DECLARE_ARGUMENT(unstuck_mode);
DECLARE_ARGUMENT(behavior);
DECLARE_ARGUMENT(seat);
DECLARE_ARGUMENT(user);
}

namespace TeamKeys {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(id);
DECLARE_ARGUMENT(style);
}

namespace StyleKeys {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(color);
}

namespace SpawnedVehicleKeys {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(type);
}

namespace SourceKeys {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(user);
DECLARE_ARGUMENT(ai);
}

namespace SkillsKeys {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(can_drive);
DECLARE_ARGUMENT(can_aim);
DECLARE_ARGUMENT(can_shoot);
DECLARE_ARGUMENT(can_select_opponent);
DECLARE_ARGUMENT(can_select_weapon);
DECLARE_ARGUMENT(velocity_error_std);
DECLARE_ARGUMENT(yaw_error_std);
DECLARE_ARGUMENT(pitch_error_std);
DECLARE_ARGUMENT(error_alpha);
DECLARE_ARGUMENT(respawn_cooldown_time);
}

namespace SpawnKeys {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(group);
DECLARE_ARGUMENT(vehicle);
}

namespace PlayerUserKeys {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(rank);
}

LateJoinPlayerFactory::LateJoinPlayerFactory(
    const std::string& filename,
    const MacroLineExecutor& macro_line_executor,
    const AssetReferences& asset_references,
    RemoteConfigAndSites& remote,
    Players& players)
    : on_user_loaded_level_token_{
        remote.sites.on_user_loaded_level,
        [this, &remote](UserInfo& user){
            if (remote.config.game.has_value() && (remote.config.game->role == RemoteRole::CLIENT)) {
                linfo() << "Not creating user due to client mode: " << user;
                return;
            }
            if (!user.random_rank.has_value()) {
                linfo() << "User \"" << user.full_name << "\" has no rank, computing a free one";
                user.random_rank.emplace(remote.sites.compute_free_user_rank());
            }
            auto it = create_rank_player_.find(*user.random_rank);
            if (it != create_rank_player_.end()) {
                linfo() << "Creating user: " << user;
                it->second();
            } else {
                linfo() << "Not creating user: " << user;
            }
        }}
{
    // Example JSON file:
    // {
    //     "library": "teams",
    //     "game_mode": "rally",
    //     "teams": {
    //         "red": { "style": { "color": [1, 0.8, 0.8] },
    //         "blue": { "style": { "color": [0.8, 0.8, 1] } }
    //     },
    //     "players": [
    //         {
    //             "controller": "pc", "name": "you", "team": "red",
    //             "spawn": { "vehicle": { "type": "tiger_tank" } }
    //         },
    //         {
    //             "controller": "npc", "name": "npc1", "team": "red",
    //             "spawn": { "vehicle": { "type": "tiger_tank" } }
    //         },
    //         ...
    //     ]
    // }
    //
    // Example macro calls:
    // macro_playback teams.create_player_and_car_for_pc decimate: player_name:you car_name:_tiger_tank TEAM:red GAME_MODE:racing IF_STYLE: R:1 G:0.8 B:0.8;
    // macro_playback teams.create_player_and_car_for_npc car_name:_tiger_tank decimate: player_name:npc1 TEAM:red  GAME_MODE:racing IF_STYLE: R:1 G:0.8 B:0.8
    //    TEAMS_WAY_POINTS_RESOURCE:TEAMS_WAY_POINTS_RESOURCE;

    try {
        nlohmann::json j;
        {
            auto f = create_ifstream(filename, std::ios::binary);
            if (f->fail()) {
                throw std::runtime_error("Could not open players JSON file for read: \"" + filename + '"');
            }
            *f >> j;
            if (f->fail()) {
                throw std::runtime_error("Could not read from \"" + filename + '"');
            }
        }
        JsonView jv{ j };
        jv.validate(ToplevelKeys::options);
        for (const auto& [name, jteam] : jv.at<std::map<std::string, nlohmann::json>>(ToplevelKeys::teams)) {
            JsonView team{jteam};
            team.validate(TeamKeys::options);
            players.add_team(team.at<NTeamCountType>(TeamKeys::id), VariableAndHash{name});
        }
        if (remote.config.game.has_value() && (remote.config.game->role == RemoteRole::CLIENT)) {
            linfo() << "Not creating players due to client mode";
            return;
        }
        auto prototypes = jv.at<std::map<std::string, nlohmann::json>>(ToplevelKeys::prototypes);
        for (const auto& [_, v] : prototypes) {
            validate(v, PlayerKeys::options);
        }
        for (const auto& [i, jplayer] : enumerate(jv.at(ToplevelKeys::players))) {
            JsonView player{jplayer};
            player.validate(PlayerKeys::options);
            if (auto rj = player.try_at(PlayerKeys::required); rj.has_value()) {
                if (!macro_line_executor.eval_boolean_expression(*rj)) {
                    linfo() << "Not creating user for slot " << i;
                    continue;
                }
            }
            linfo() << "Create user for slot " << i;
            auto inherits_from = player.try_at<std::vector<std::string>>(PlayerKeys::inherits_from);
            std::string spawner_name = player.at<std::string>(PlayerKeys::name);
            auto get = [&inherits_from, &prototypes, &player, &spawner_name]<class... TKeys>(TKeys... path){
                {
                    auto res = player.try_resolve(path...);
                    if (res.has_value()) {
                        return *res;
                    }
                }
                if (inherits_from.has_value()) {
                    for (const auto& i : *inherits_from) {
                        auto pr = prototypes.find(i);
                        if (pr == prototypes.end()) {
                            throw std::runtime_error("Could not find prototype with name \"" + i + '"');
                        }
                        JsonView prv{pr->second};
                        auto res = prv.try_resolve(path...);
                        if (res.has_value()) {
                            return *res;
                        }
                    }
                }
                throw std::runtime_error(
                    "Could not find key \"" + join_arguments("/", path...) +
                    "\" in player or defaults. Player: \"" + spawner_name + '"');
            };
            auto team = player.try_at_non_null<std::string>(PlayerKeys::team);
            auto color = team.has_value()
                ? jv.resolve_t<UFixedArray<float, 3>>(ToplevelKeys::teams, *team, TeamKeys::style, StyleKeys::color)
                : fixed_ones<float, 3>();
            auto spawn_group = player.resolve_default<std::string>("", PlayerKeys::spawn, SpawnKeys::group);
            auto vehicle_name = player.resolve_t<std::string>(PlayerKeys::spawn, SpawnKeys::vehicle, SpawnedVehicleKeys::type);
            const auto& vars = asset_references["vehicles"].at(vehicle_name).rp;
            if (auto controller = player.try_at<std::string>(PlayerKeys::controller); controller.has_value()) {
                nlohmann::json let{
                    {"asset_id", vehicle_name},
                    {"spawn_group", spawn_group},
                    {"team", team.has_value() ? nlohmann::json(*team) : nlohmann::json()},
                    {"player_role", get(PlayerKeys::player_role).get<std::string>()},
                    {"initial_behavior", get(PlayerKeys::behavior).get<std::string>()},
                    {"seat", get(PlayerKeys::seat).get<std::string>()},
                    {"unstuck_mode", get(PlayerKeys::unstuck_mode).get<std::string>()},
                    {"if_human_style", true},
                    {"if_car_body_renderable_style", true},
                    {"color", color},
                    {"user_drive", get(PlayerKeys::skills, SourceKeys::user, SkillsKeys::can_drive)},
                    {"user_aim", get(PlayerKeys::skills, SourceKeys::user, SkillsKeys::can_aim)},
                    {"user_shoot", get(PlayerKeys::skills, SourceKeys::user, SkillsKeys::can_shoot)},
                    {"ai_drive", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::can_drive)},
                    {"ai_aim", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::can_aim)},
                    {"ai_shoot", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::can_shoot)},
                    {"ai_select_opponent", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::can_select_opponent)},
                    {"ai_select_weapon", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::can_select_weapon)},
                    {"velocity_error_std", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::velocity_error_std)},
                    {"yaw_error_std", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::yaw_error_std)},
                    {"pitch_error_std", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::pitch_error_std)},
                    {"error_alpha", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::error_alpha)},
                    {"respawn_cooldown_time", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::respawn_cooldown_time)},
                    {"mute", false}
                };
                JsonMacroArguments locals{{
                    {ToplevelKeys::library, jv.at<std::string>(ToplevelKeys::library)},
                    {"vehicle_class", vars.database.at<std::string>("vehicle_class")},
                    {"controller", *controller}}};
                auto create_player = [
                    controller = std::move(*controller),
                    user = player.try_at(PlayerKeys::user),
                    mle0 = macro_line_executor,
                    locals0 = std::move(locals),
                    spawner_name0=std::move(spawner_name),
                    let0=std::move(let),
                    &remote]() -> std::optional<NUserCountType>
                {
                    auto locals = locals0;
                    auto spawner_name = spawner_name0;
                    auto let = let0;
                    DanglingBaseClassPtr<const UserInfo> u = nullptr;
                    if (controller == "pc") {
                        if (!user.has_value()) {
                            throw std::runtime_error("\"pc\" controller requires \"user\"");
                        }
                        auto rank = JsonView{*user}.at<NUserCountType>(PlayerUserKeys::rank);
                        u = remote.sites.try_get_user_by_rank(rank);
                        if ((u == nullptr) || ((u->type == UserType::REMOTE) && (u->get_status() != UserStatus::LEVEL_LOADED))) {
                            return rank;
                        }
                        let["full_user_name"] = u->full_name;
                        spawner_name += '_' + u->full_name;
                        if (u->type == UserType::LOCAL) {
                            let["user_is_local"] = true;
                            let["local_user_id"] = u->user_id;
                        } else {
                            let["user_is_local"] = false;
                        }
                    } else if (controller == "npc") {
                        if (user.has_value()) {
                            auto rank = JsonView{*user}.at<NUserCountType>(PlayerUserKeys::rank);
                            let["replacement_rank"] = rank;
                        } else {
                            let["replacement_rank"] = nlohmann::json();
                        }
                    } else {
                        throw std::runtime_error("Unknown controller: \"" + controller + "\". Known controllers: \"pc\", \"npc\"");
                    }
                    let["spawner_name"] = spawner_name;
                    let["player_name"] = spawner_name;

                    nlohmann::json line{
                        {
                            MacroKeys::playback,
                            "$library.create_player_and_$vehicle_class-_for_$controller"
                        }
                    };
                    auto mle = mle0.inserted_block_arguments(std::move(let));
                    mle(line, &locals);
                    return std::nullopt;
                };
                auto deferred_rank = create_player();
                if (deferred_rank.has_value()) {
                    if (!create_rank_player_.try_emplace(*deferred_rank, std::move(create_player)).second) {
                        throw std::runtime_error("Player with rank \"" + std::to_string(*deferred_rank + 0) + "\" already exists");
                    }
                }
            } else {
                nlohmann::json let{
                    {"spawner_name", spawner_name},
                    {"asset_id", vehicle_name},
                    {"spawn_group", spawn_group},
                    {"team", team.has_value() ? nlohmann::json(*team) : nlohmann::json()},
                    {"if_human_style", true},
                    {"if_car_body_renderable_style", true},
                    {"color", color},
                    {"velocity_error_std", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::velocity_error_std)},
                    {"yaw_error_std", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::yaw_error_std)},
                    {"pitch_error_std", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::pitch_error_std)},
                    {"error_alpha", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::error_alpha)},
                    {"respawn_cooldown_time", get(PlayerKeys::skills, SourceKeys::ai, SkillsKeys::respawn_cooldown_time)},
                    {"mute", false}
                };
                JsonMacroArguments locals{{
                    {ToplevelKeys::library, jv.at<std::string>(ToplevelKeys::library)},
                    {"vehicle_class", vars.database.at<std::string>("vehicle_class")}}
                };
                nlohmann::json line{
                    {
                        MacroKeys::playback,
                        "$library.create_spawner_and_$vehicle_class"
                    }
                };
                macro_line_executor.inserted_block_arguments(std::move(let))(line, &locals);
            }
        }
    } catch (const nlohmann::detail::exception& e) {
        throw std::runtime_error(e.what());
    }
}
