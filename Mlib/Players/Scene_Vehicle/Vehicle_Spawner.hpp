#pragma once
#include <Mlib/Hashing/Variable_And_Hash.hpp>
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Memory/Dangling_List.hpp>
#include <Mlib/Memory/Destruction_Functions.hpp>
#include <Mlib/Memory/Object_Pool.hpp>
#include <Mlib/Physics/Interfaces/ISpawner.hpp>
#include <Mlib/Scene_Config/Remote_Integers.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <Mlib/Scene_Graph/Spawn_Arguments.hpp>
#include <chrono>
#include <functional>
#include <list>
#include <memory>
#include <optional>
#include <string>

namespace Mlib {

class RemoteSites;
class Scene;
template <class TDir, class TPos, size_t n>
class TransformationMatrix;
class SceneVehicle;
class RigidBodyVehicle;
class Player;

enum class SpawnVehicleAlreadySetBehavior {
    THROW,
    UPDATE
};

SpawnVehicleAlreadySetBehavior spawn_vehicle_already_set_behavior_from_string(const std::string& s);

enum class SpawnTrigger {
    NONE,
    BYSTANDERS,
    TEAM_DEATHMATCH
};

SpawnTrigger spawn_trigger_from_string(const std::string& s);

class VehicleSpawner final : public ISpawner, public virtual DanglingBaseClass {
    VehicleSpawner(const VehicleSpawner&) = delete;
    VehicleSpawner& operator = (const VehicleSpawner&) = delete;
public:
    using DependenciesAreMet = std::function<bool()>;
    using TrySpawnVehicle = std::function<bool(
        const GeometrySpawnArguments& geom,
        const NodeSpawnArguments* node)>;

    VehicleSpawner(
        RemoteSites& remote_sites,
        Scene& scene,
        NodeSpawnArguments node_args,
        std::optional<NTeamCountType> team_id,
        std::optional<VariableAndHash<std::string>> team_name,
        std::optional<NUserCountType> replacement_rank,
        std::string group_name,
        SpawnTrigger spawn_trigger);
    ~VehicleSpawner();

    // ISpawner
    virtual DanglingBaseClassPtr<IPlayer> player() override;

    // Misc
    float get_respawn_cooldown_time() const;
    void set_respawn_cooldown_time(float respawn_cooldown_time);
    float get_time_since_deletion() const;

    std::optional<NTeamCountType> get_team_id() const;
    const std::optional<VariableAndHash<std::string>>& get_team_name() const;
    const std::string& get_group_name() const;
    
    bool has_player() const;
    void set_player(
        const DanglingBaseClassRef<Player>& player,
        std::string role);
    DanglingBaseClassRef<Player> get_player();
    
    bool has_scene_vehicle() const;
    DanglingBaseClassRef<SceneVehicle> get_primary_scene_vehicle();
    DanglingBaseClassRef<const SceneVehicle> get_primary_scene_vehicle() const;
    DanglingBaseClassRef<const DanglingList<SceneVehicle>> get_scene_vehicles(SourceLocation loc) const;
    void set_scene_vehicles(std::list<std::unique_ptr<SceneVehicle, DeleteFromPool<SceneVehicle>>>&& scene_vehicle);
    
    void set_spawn_vehicle(
        DependenciesAreMet depends_are_met,
        TrySpawnVehicle try_spawn_vehicle,
        SpawnVehicleAlreadySetBehavior vehicle_spawner_already_set_behavior);
    bool dependencies_are_met() const;
    bool try_spawn(const GeometrySpawnArguments& geometry);
    void delete_vehicle();

    bool wants_to_idle(SpawnTrigger trigger) const;

    float get_time_since_spawn() const;
    float get_time_since_spotted_by_vip() const;
    void notify_spotted_by_vip();

    void advance_time(float dt);

    void check_consistency() const;

    void set_spawn_infos(bool is_parking, bool is_pedestrian);
    bool spawns_parking() const;
    bool spawns_pedestrian() const;
private:
    void notify_spawn();
    RemoteSites& remote_sites_;
    Scene& scene_;
    DependenciesAreMet dependencies_are_met_;
    TrySpawnVehicle try_spawn_vehicle_;
    DanglingList<SceneVehicle> scene_vehicles_;
    DanglingBaseClassPtr<Player> player_;
    std::string role_;
    DestructionFunctionsRemovalTokens on_player_destroy_;
    DestructionFunctionsRemovalTokens on_primary_scene_vehicle_node_destroy_;
    NodeSpawnArguments node_args_;
    std::optional<NTeamCountType> team_id_;
    std::optional<VariableAndHash<std::string>> team_name_;
    std::optional<NUserCountType> replacement_rank_;
    std::string group_name_;
    SpawnTrigger spawn_trigger_;
    float time_since_spawn_;
    float time_since_deletion_;
    float time_since_spotted_by_vip_;
    float respawn_cooldown_time_;
    bool spawns_parking_;
    bool spawns_pedestrian_;
};

}
