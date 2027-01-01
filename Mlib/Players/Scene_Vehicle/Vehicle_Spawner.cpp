#include "Vehicle_Spawner.hpp"
#include <Mlib/Os/Threads/Throwing_Lock_Guard.hpp>
#include <Mlib/Players/Advance_Times/Player.hpp>
#include <Mlib/Players/Containers/Remote_Sites.hpp>
#include <Mlib/Players/Scene_Vehicle/Scene_Vehicle.hpp>
#include <Mlib/Scene_Graph/Containers/Scene.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <Mlib/Scene_Graph/Spawn_Arguments.hpp>
#include <Mlib/Scene_Graph/Spawn_Point.hpp>
#include <sstream>
#include <stdexcept>

using namespace Mlib;

SpawnVehicleAlreadySetBehavior Mlib::spawn_vehicle_already_set_behavior_from_string(
    const std::string& s)
{
    static const std::map<std::string, SpawnVehicleAlreadySetBehavior> m{
        {"throw", SpawnVehicleAlreadySetBehavior::THROW},
        {"update", SpawnVehicleAlreadySetBehavior::UPDATE}
    };
    auto it = m.find(s);
    if (it == m.end()) {
        throw std::runtime_error("Unknown SpawnVehicleAlreadySetBehavior: \"" + s + '"');
    }
    return it->second;
}

SpawnTrigger Mlib::spawn_trigger_from_string(const std::string& s) {
    static const std::map<std::string, SpawnTrigger> m{
        {"none", SpawnTrigger::NONE},
        {"bystanders", SpawnTrigger::BYSTANDERS},
        {"team_deathmatch", SpawnTrigger::TEAM_DEATHMATCH}
    };
    auto it = m.find(s);
    if (it == m.end()) {
        throw std::runtime_error("Unknown SpawnTrigger: \"" + s + '"');
    }
    return it->second;
}

VehicleSpawner::VehicleSpawner(
    RemoteSites& remote_sites,
    Scene& scene,
    NodeSpawnArguments node_args,
    std::optional<NTeamCountType> team_id,
    std::optional<VariableAndHash<std::string>> team_name,
    std::optional<NUserCountType> replacement_rank,
    std::string group_name,
    SpawnTrigger spawn_trigger)
    : remote_sites_{ remote_sites }
    , scene_{ scene }
    , player_{ nullptr }
    , on_player_destroy_{ nullptr, CURRENT_SOURCE_LOCATION }
    , on_primary_scene_vehicle_node_destroy_{ nullptr, CURRENT_SOURCE_LOCATION }
    , node_args_{ std::move(node_args) }
    , team_id_{ team_id }
    , team_name_{ std::move(team_name) }
    , replacement_rank_{ replacement_rank }
    , group_name_{ std::move(group_name) }
    , spawn_trigger_{ spawn_trigger }
    , time_since_spawn_{ NAN }
    , time_since_deletion_{ 0.f }
    , time_since_spotted_by_vip_{ NAN }
    , respawn_cooldown_time_{ 0.f }
    , spawns_parking_{ false }
    , spawns_pedestrian_{ false }
{}

VehicleSpawner::~VehicleSpawner() {
    if (!scene_vehicles_.empty()) {
        verbose_abort("Spawner with suffix \"" + node_args_.suffix + "\": ~VehicleSpawner: Scene vehicles remaining");
    }
}

DanglingBaseClassPtr<IPlayer> VehicleSpawner::player() {
    return player_;
}

std::optional<NTeamCountType> VehicleSpawner::get_team_id() const {
    return team_id_;
}

const std::optional<VariableAndHash<std::string>>& VehicleSpawner::get_team_name() const {
    return team_name_;
}

bool VehicleSpawner::wants_to_idle(SpawnTrigger spawn_trigger) const {
    if (spawn_trigger_ != spawn_trigger) {
        return true;
    }
    if (!replacement_rank_.has_value()) {
        return false;
    }
    return remote_sites_.try_get_user_by_rank(*replacement_rank_) != nullptr;
}

const std::string& VehicleSpawner::get_group_name() const {
    return group_name_;
}

bool VehicleSpawner::has_player() const {
    return (player_ != nullptr);
}

void VehicleSpawner::set_player(
    const DanglingBaseClassRef<Player>& player,
    std::string role)
{
    if (player_ != nullptr) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Player already set");
    }
    player_ = player.ptr();
    on_player_destroy_.set(player_->on_destroy.deflt, CURRENT_SOURCE_LOCATION);
    on_player_destroy_.add([this]() { player_ = nullptr; }, CURRENT_SOURCE_LOCATION);
    role_ = std::move(role);
}

DanglingBaseClassRef<Player> VehicleSpawner::get_player() {
    if (player_ == nullptr) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Player not set");
    }
    return *player_;
}

float VehicleSpawner::get_respawn_cooldown_time() const {
    return respawn_cooldown_time_;
}

void VehicleSpawner::set_respawn_cooldown_time(float respawn_cooldown_time) {
    respawn_cooldown_time_ = respawn_cooldown_time;
}

float VehicleSpawner::get_time_since_deletion() const {
    return time_since_deletion_;
}

void VehicleSpawner::set_spawn_vehicle(
    DependenciesAreMet depends_are_met,
    TrySpawnVehicle try_spawn_vehicle,
    SpawnVehicleAlreadySetBehavior vehicle_spawner_already_set_behavior)
{
    if ((dependencies_are_met_ || try_spawn_vehicle_) &&
        (vehicle_spawner_already_set_behavior == SpawnVehicleAlreadySetBehavior::THROW))
    {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Spawn vehicle function already set");
    }
    dependencies_are_met_ = std::move(depends_are_met);
    try_spawn_vehicle_ = std::move(try_spawn_vehicle);
}

void VehicleSpawner::check_consistency() const {
    if (player_ != nullptr) {
        if (player_->has_scene_vehicle() != !scene_vehicles_.empty()) {
            throw std::runtime_error(
                (std::stringstream() << "VehicleSpawner inconsistency detected: " <<
                (int)player_->has_scene_vehicle() << " - " <<
                (int)!scene_vehicles_.empty()).str());
        }
    }
}

bool VehicleSpawner::has_scene_vehicle() const {
    check_consistency();
    return !scene_vehicles_.empty();
}

DanglingBaseClassRef<SceneVehicle> VehicleSpawner::get_primary_scene_vehicle() {
    if (scene_vehicles_.empty()) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Scene vehicles not set");
    }
    return scene_vehicles_.front().object();
}

DanglingBaseClassRef<const SceneVehicle> VehicleSpawner::get_primary_scene_vehicle() const {
    return const_cast<VehicleSpawner*>(this)->get_primary_scene_vehicle();
}

DanglingBaseClassRef<const DanglingList<SceneVehicle>> VehicleSpawner::get_scene_vehicles(SourceLocation loc) const {
    return { scene_vehicles_, loc };
}

void VehicleSpawner::set_scene_vehicles(
    std::list<std::unique_ptr<SceneVehicle, DeleteFromPool<SceneVehicle>>>&& scene_vehicles)
{
    ThrowingLockGuard delete_lock{scene_.delete_node_mutex};
    if (!scene_vehicles_.empty()) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Scene vehicles already set");
    }
    if (scene_vehicles.empty()) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Scene vehicles list is empty");
    }
    for (const auto& v : scene_vehicles) {
        if (v->scene_node_name()->empty()) {
            throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Rigid body scene node name is empty");
        }
        if (v->scene_node()->shutdown_phase() != ShutdownPhase::NONE) {
            throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Player received scene node that is shutting down");
        }
    }
    for (auto& l : scene_vehicles) {
        auto res = scene_vehicles_.emplace_back(
            DanglingBaseClassRef<SceneVehicle>{*l, CURRENT_SOURCE_LOCATION},
            CURRENT_SOURCE_LOCATION);
        l.release();
        res->on_destroy([this](){
            if (scene_vehicles_.size() == 1) {
                time_since_spawn_ = NAN;
                time_since_deletion_ = 0.f;
                time_since_spotted_by_vip_ = NAN;
            }
        }, CURRENT_SOURCE_LOCATION);
    }
    if (has_player()) {
        on_primary_scene_vehicle_node_destroy_.set(
            get_primary_scene_vehicle()->scene_node()->on_destroy.deflt,
            CURRENT_SOURCE_LOCATION);
        on_primary_scene_vehicle_node_destroy_.add([this](){
            if (scene_vehicles_.size() > 1) {
                delete_vehicle();
            }
        }, CURRENT_SOURCE_LOCATION);
        player_->set_vehicle_spawner(*this, role_);
    }
}

bool VehicleSpawner::dependencies_are_met() const {
    ThrowingLockGuard delete_lock{scene_.delete_node_mutex};
    if (!dependencies_are_met_) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Dependencies not initialized");
    }
    return dependencies_are_met_();
}

bool VehicleSpawner::try_spawn(const GeometrySpawnArguments& geometry)
{
    ThrowingLockGuard delete_lock{scene_.delete_node_mutex};
    if (!try_spawn_vehicle_) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Vehicle spawner not initialized");
    }
    if (geometry.action == SpawnAction::DRY_RUN) {
        return try_spawn_vehicle_(geometry, nullptr);
    }
    if (geometry.action != SpawnAction::DO_IT) {
        verbose_abort("Spawner with suffix \"" + node_args_.suffix + "\": Unknown spawn action: " + std::to_string((int)geometry.action));
    }
    if (has_player() && player_->has_scene_vehicle()) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Player \"" + *player_->id() + "\" already has a vehicle before spawning");
    }
    if (!scene_vehicles_.empty()) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Scene vehicles already set before spawning");
    }
    if (!try_spawn_vehicle_(geometry, &node_args_)) {
        if (!scene_vehicles_.empty()) {
            verbose_abort("Spawner with suffix \"" + node_args_.suffix + "\": Scene vehicles set after failed spawning");
        }
        if (has_player() && player_->has_scene_vehicle()) {
            verbose_abort("Spawner with suffix \"" + node_args_.suffix + "\": Player \"" + *player_->id() + "\" has a vehicle after failed spawning");
        }
        return false;
    } else {
        if (scene_vehicles_.empty()) {
            verbose_abort("Spawner with suffix \"" + node_args_.suffix + "\": Scene vehicles not set after spawning");
        }
        if (has_player() && (&player_->vehicle().get() != &get_primary_scene_vehicle().get())) {
            verbose_abort("Spawner with suffix \"" + node_args_.suffix + "\": Player vehicle not set correctly after spawning");
        }
        notify_spawn();
        return true;
    }
}

void VehicleSpawner::delete_vehicle() {
    ThrowingLockGuard delete_lock{scene_.delete_node_mutex};
    while (has_scene_vehicle()) {
        auto n = scene_vehicles_.back()->scene_node_name();
        scene_.delete_root_node(n);
    }
}

void VehicleSpawner::notify_spawn() {
    ThrowingLockGuard delete_lock{scene_.delete_node_mutex};
    if (scene_vehicles_.empty()) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": Scene vehicles not set");
    }
    if (has_player()) {
        player_->single_waypoint_.notify_spawn();
    }
    time_since_spawn_ = 0.f;
    time_since_spotted_by_vip_ = INFINITY;
}

float VehicleSpawner::get_time_since_spawn() const {
    if (std::isnan(time_since_spawn_)) {
        throw std::runtime_error("Spawner with suffix \"" + node_args_.suffix + "\": \"get_time_since_spawn\" requires previous call to \"notify_spawn\"");
    }
    return time_since_spawn_;
}

float VehicleSpawner::get_time_since_spotted_by_vip() const {
    if (std::isnan(time_since_spotted_by_vip_)) {
        throw std::runtime_error(
            "Spawner with suffix \"" + node_args_.suffix + "\": "
            "\"get_time_since_spotted_by_vip\" requires previous call to "
            "\"notify_spawn\" or \"notify_spotted_by_vip\"");
    }
    return time_since_spotted_by_vip_;
}

void VehicleSpawner::notify_spotted_by_vip() {
    ThrowingLockGuard delete_lock{scene_.delete_node_mutex};
    time_since_spotted_by_vip_ = 0.f;
}

void VehicleSpawner::advance_time(float dt) {
    time_since_spawn_ += dt;
    time_since_deletion_ += dt;
    time_since_spotted_by_vip_ += dt;
}

void VehicleSpawner::set_spawn_infos(bool is_parking, bool is_pedestrian) {
    spawns_parking_ = is_parking;
    spawns_pedestrian_ = is_pedestrian;
}

bool VehicleSpawner::spawns_parking() const {
    return spawns_parking_;
}
bool VehicleSpawner::spawns_pedestrian() const {
    return spawns_pedestrian_;
}
