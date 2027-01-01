#include "Remote_Rigid_Body_Vehicle.hpp"
#include <Mlib/Components/Rigid_Body_Vehicle.hpp>
#include <Mlib/Geometry/Coordinates/To_Tait_Bryan_Angles.hpp>
#include <Mlib/Geometry/Instance/Rendering_Dynamics.hpp>
#include <Mlib/Json/Base.hpp>
#include <Mlib/Json/Json_View.hpp>
#include <Mlib/Math/Is_Newer.hpp>
#include <Mlib/Math/Transformation/Quaternion.hpp>
#include <Mlib/Memory/Object_Pool.hpp>
#include <Mlib/Os/Io/Serialize/Serialize.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle_Flags.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle_Flags_Local.hpp>
#include <Mlib/Remote/Incremental_Objects/Known_Fields.hpp>
#include <Mlib/Remote/Incremental_Objects/Object_Lifetime_Status.hpp>
#include <Mlib/Remote/Incremental_Objects/Proxy_Tasks.hpp>
#include <Mlib/Remote/Incremental_Objects/Transmission_History.hpp>
#include <Mlib/Remote/Incremental_Objects/Transmitted_Fields.hpp>
#include <Mlib/Remote/Remote_Check.hpp>
#include <Mlib/Scene/Load_Scene_Functions/Fast_Macros/Create_Generic_Avatar.hpp>
#include <Mlib/Scene/Load_Scene_Functions/Fast_Macros/Create_Generic_Car.hpp>
#include <Mlib/Scene/Load_Scene_Functions/Remote/Avatar_Parameters.hpp>
#include <Mlib/Scene/Load_Scene_Functions/Remote/Car_Parameters.hpp>
#include <Mlib/Scene/Load_Scene_Functions/Remote/Vehicle_Parameters.hpp>
#include <Mlib/Scene/Physics_Scene.hpp>
#include <Mlib/Scene/Remote/Create_Cache_Tokens.hpp>
#include <Mlib/Scene/Remote/Location_History/Vehicle_Location_History.hpp>
#include <Mlib/Scene/Remote/Location_History/Vehicle_Location_Io.hpp>
#include <Mlib/Scene/Remote/Remote_Privileges.hpp>
#include <Mlib/Scene/Remote/Remote_Scene.hpp>
#include <Mlib/Scene/Remote/Remote_Scene_Object_Priority.hpp>
#include <Mlib/Scene/Remote/Remote_Scene_Object_Type.hpp>
#include <Mlib/Scene_Config/Interpolation_Thresholds.hpp>
#include <Mlib/Scene_Config/Remote_Integers.hpp>
#include <Mlib/Scene_Graph/Containers/Scene.hpp>
#include <Mlib/Scene_Graph/Elements/Make_Scene_Node.hpp>
#include <Mlib/Scene_Graph/Elements/Rendering_Strategies.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Time.hpp>

using namespace Mlib;

static_assert(sizeof(FixedArray<ScenePos, 3>) == 3 * 8);
static_assert(sizeof(FixedArray<SceneDir, 3>) == 3 * 4);

enum class RigidBodyTransmittedFields: TransmittedFieldsType {
    NONZERO = (TransmittedFieldsType)TransmittedFields::END,
    INITIAL = (TransmittedFieldsType)TransmittedFields::END << 1,
    OWNERSHIP = (TransmittedFieldsType)TransmittedFields::END << 2,
};

inline TransmittedFields operator & (TransmittedFields a, RigidBodyTransmittedFields b) {
    return (TransmittedFields)((TransmittedFieldsType)a & (TransmittedFieldsType)b);
}

inline TransmittedFields operator | (TransmittedFields a, RigidBodyTransmittedFields b) {
    return (TransmittedFields)((TransmittedFieldsType)a | (TransmittedFieldsType)b);
}

inline TransmittedFields& operator |= (TransmittedFields& a, RigidBodyTransmittedFields b) {
    (TransmittedFieldsType&)a |= (TransmittedFieldsType)b;
    return a;
}

RemoteRigidBodyVehicle::RemoteRigidBodyVehicle(
    IoVerbosity verbosity,
    RemoteSceneObjectType type,
    const RemoteObjectId& remote_object_id,
    nlohmann::json initial,
    std::string node_suffix,
    const DanglingBaseClassRef<RigidBodyVehicle>& rb,
    const DanglingBaseClassRef<PhysicsScene>& physics_scene)
    : proxy_object_cache_token_{ create_cache_object_token(physics_scene.get(), remote_object_id) }
    , type_{ type }
    , initial_( std::move(initial) )
    , node_suffix_{ std::move(node_suffix) }
    , rb_{ rb.ptr() }
    , physics_scene_{ physics_scene }
    , verbosity_{ verbosity }
    , rb_on_destroy_{ rb->on_destroy.deflt, CURRENT_SOURCE_LOCATION }
{
    if (any(verbosity_ & IoVerbosity::METADATA)) {
        linfo() << "Create RemoteRigidBodyVehicle \"" << rb_->name() << '"';
    }
    rb_on_destroy_.add([this](){ global_object_pool.remove(this); }, CURRENT_SOURCE_LOCATION);
    if (physics_scene_->remote_scene_ == nullptr) {
        verbose_abort("RemoteRigidBodyVehicle: Remote scene is null");
    }
    rb->local_site_id_.emplace(physics_scene->remote_scene_->local_site_id());
}

RemoteRigidBodyVehicle::~RemoteRigidBodyVehicle() {
    if (rb_ == nullptr) {
        verbose_abort("RemoteRigidBodyVehicle: Rigid body is null");
    }
    if (!rb_->remote_object_id_.has_value()) {
        verbose_abort("RemoteRigidBodyVehicle: Rigid body has no remote object ID");
    }
    if (any(verbosity_ & IoVerbosity::METADATA)) {
        linfo() << "Destroy RemoteRigidBodyVehicle " << *rb_->remote_object_id_;
    }
    if (physics_scene_->remote_scene_ == nullptr) {
        verbose_abort("RemoteRigidBodyVehicle: Remote scene is null");
    }
    physics_scene_->remote_scene_->try_remove(*rb_->remote_object_id_);
    if (rb_ != nullptr) {
        global_object_pool.remove(rb_.release());
    }
    on_destroy.clear();
}

DanglingBaseClassPtr<RemoteRigidBodyVehicle> RemoteRigidBodyVehicle::try_create_from_stream(
    RemoteSceneObjectType type,
    PhysicsScene& physics_scene,
    BinaryBitwiseWordsReader& reader,
    RemoteSiteId sender_site_id,
    TransmittedFields transmitted_fields,
    ObjectLifetimeStatus lifetime_status,
    const RemoteObjectId& remote_object_id,
    ProxyObjectsCaches& proxy_objects_caches,
    const IncrementalVersionsRead& versions,
    TransmissionHistoryReader& transmission_history_reader,
    IoVerbosity verbosity)
{
    if (any(transmitted_fields & ~(
        TransmittedFields::SITE_ID |
        TransmittedFields::END |
        RigidBodyTransmittedFields::INITIAL |
        RigidBodyTransmittedFields::OWNERSHIP |
        RigidBodyTransmittedFields::NONZERO)))
    {
        throw std::runtime_error("RemoteRigidBodyVehicle::try_create_from_stream: Unknown transmitted fields");
    }
    auto initial = nlohmann::json::object();
    if (any(transmitted_fields & RigidBodyTransmittedFields::INITIAL)) {
        [&](){
            switch (type) {
            case RemoteSceneObjectType::RIGID_BODY_CAR:
                initial[CarParameters::asset_id] = reader.read_string<StringLengthType>("asset_id");
                initial[CarParameters::suffix] = reader.read_string<StringLengthType>("suffix");
                initial[CarParameters::if_car_body_renderable_style] = reader.read_bool_bit("if_car_body_renderable_style");
                initial[CarParameters::if_damageable] = reader.read_bool_bit("if_damageable");
                initial[CarParameters::waiting_for_initial_kinematic_state] = true;
                initial[CarParameters::parking_brake_pulled] = reader.read_bool_bit("parking_brake_pulled");
                initial[CarParameters::color] = reader.read_binary<EFixedArray<float, 3>>("color");
                initial[CarParameters::velocity] = reader.read_binary<EFixedArray<float, 3>>("velocity");
                initial[CarParameters::angular_velocity] = reader.read_binary<EFixedArray<float, 3>>("angular_velocity");
                initial[CarParameters::velocity_error_std] = reader.read_binary<float>("velocity_error_std");
                initial[CarParameters::error_alpha] = reader.read_binary<float>("error_alpha");
                initial[CarParameters::yaw_error_std] = reader.read_binary<float>("yaw_error_std");
                initial[CarParameters::pitch_error_std] = reader.read_binary<float>("pitch_error_std");
                initial[CarParameters::mute] = false;
                initial[CarParameters::if_with_graphics] = true;
                initial[CarParameters::if_with_physics] = true;
                return;
            case RemoteSceneObjectType::RIGID_BODY_AVATAR:
                initial[AvatarParameters::asset_id] = reader.read_string<StringLengthType>("asset_id");
                initial[AvatarParameters::suffix] = reader.read_string<StringLengthType>("suffix");
                initial[AvatarParameters::if_human_style] = reader.read_bool_bit("if_human_style");
                initial[AvatarParameters::if_damageable] = reader.read_bool_bit("if_damageable");
                initial[AvatarParameters::waiting_for_initial_kinematic_state] = true;
                initial[AvatarParameters::parking_brake_pulled] = reader.read_bool_bit("parking_brake_pulled");
                initial[AvatarParameters::color] = reader.read_binary<EFixedArray<float, 3>>("color");
                initial[AvatarParameters::velocity] = reader.read_binary<EFixedArray<float, 3>>("velocity");
                initial[AvatarParameters::angular_velocity] = reader.read_binary<EFixedArray<float, 3>>("angular_velocity");
                initial[AvatarParameters::velocity_error_std] = reader.read_binary<float>("velocity_error_std");
                initial[AvatarParameters::error_alpha] = reader.read_binary<float>("error_alpha");
                initial[AvatarParameters::locked_on_angle] = reader.read_binary<float>("locked_on_angle");
                initial[AvatarParameters::yaw_error_std] = reader.read_binary<float>("yaw_error_std");
                initial[AvatarParameters::pitch_error_std] = reader.read_binary<float>("pitch_error_std");
                initial[AvatarParameters::pitch_min] = reader.read_binary<float>("pitch_min");
                initial[AvatarParameters::pitch_max] = reader.read_binary<float>("pitch_max");
                initial[AvatarParameters::dpitch_max] = reader.read_binary<float>("dpitch_max");
                initial[AvatarParameters::dyaw_max] = reader.read_binary<float>("dyaw_max");
                initial[AvatarParameters::steering_multiplier] = reader.read_binary<float>("steering_multiplier");
                initial[AvatarParameters::animation_resource_wo_gun] = reader.read_string<StringLengthType>("animation_resource_wo_gun");
                initial[AvatarParameters::animation_resource_w_gun] = reader.read_string<StringLengthType>("animation_resource_w_gun");
                initial[AvatarParameters::y_fov] = reader.read_binary<float>("y_fov");
                initial[AvatarParameters::near_plane] = reader.read_binary<float>("near_plane");
                initial[AvatarParameters::far_plane] = reader.read_binary<float>("far_plane");
                initial[AvatarParameters::with_gun] = reader.read_binary<bool>("with_gun");
                initial[AvatarParameters::mute] = false;
                initial[AvatarParameters::if_with_graphics] = true;
                initial[AvatarParameters::if_with_physics] = true;
                return;
            case RemoteSceneObjectType::REMOTE_USERS:
            case RemoteSceneObjectType::PLAYER:
            case RemoteSceneObjectType::COUNTDOWN:
            case RemoteSceneObjectType::GAME_STATISTICS:
                throw std::runtime_error("RemoteRigidBodyVehicle: Unexpected object type");
            }
            throw std::runtime_error("RemoteRigidBodyVehicle: Unknown scene object type");
        }();
    }
    std::unique_ptr<ProxyObjectCacheEntry> cache;
    [&](){
        switch (type) {
        case RemoteSceneObjectType::RIGID_BODY_CAR:
            {
                auto vcache = std::make_unique<VehicleRemoteRigidBodyVehicleCache>();
                if (lifetime_status == ObjectLifetimeStatus::DELETED) {
                    read_vehicle_location_and_forget(*vcache, reader);
                } else {
                    read_vehicle_location(*vcache, reader, versions);
                }
                cache = std::move(vcache);
            }
            return;
        case RemoteSceneObjectType::RIGID_BODY_AVATAR:
            {
                auto vcache = std::make_unique<AvatarRemoteRigidBodyVehicleCache>();
                if (lifetime_status == ObjectLifetimeStatus::DELETED) {
                    read_vehicle_location_and_forget(*vcache, reader);
                } else {
                    read_vehicle_location(*vcache, reader, versions);
                }
                cache = std::move(vcache);
            }
            return;
        case RemoteSceneObjectType::REMOTE_USERS:
        case RemoteSceneObjectType::PLAYER:
        case RemoteSceneObjectType::COUNTDOWN:
        case RemoteSceneObjectType::GAME_STATISTICS:
            throw std::runtime_error("RemoteRigidBodyVehicle: Unexpected object type");
        }
        throw std::runtime_error("RemoteRigidBodyVehicle: Unknown scene object type");
    }();
    auto flags = reader.read_bits<RigidBodyVehicleFlags>(RIGID_BODY_VEHICLE_FLAGS_NBITS, "rigid body flags");
    std::optional<RemoteSiteId> owner_site_id;
    if (any(transmitted_fields & RigidBodyTransmittedFields::OWNERSHIP)) {
        owner_site_id.emplace(reader.read_binary<RemoteSiteId>("owner_site_id"));
    } else if (lifetime_status != ObjectLifetimeStatus::DELETED) {
        if (remote_object_id.site_id != sender_site_id) {
            throw std::runtime_error((std::stringstream() <<
                "Object site ID " << (remote_object_id.site_id + 0) <<
                " does not equal sender site ID " << (sender_site_id + 0)).str());
        }
        owner_site_id.emplace(sender_site_id);
    }
    if (remote_end_check_enabled()) {
        auto end = reader.read_binary<RemoteSceneObjectType>("inverted scene object type");
        if (end != ~type) {
            throw std::runtime_error("Invalid rigid body vehicle end (0)");
        }
    }
    if ((type != RemoteSceneObjectType::RIGID_BODY_CAR) &&
        (type != RemoteSceneObjectType::RIGID_BODY_AVATAR))
    {
        throw std::runtime_error("RemoteRigidBodyVehicle: Unexpected remote scene object type");
    }
    if (physics_scene.remote_scene_ == nullptr) {
        throw std::runtime_error("RemoteRigidBodyVehicle: Remote scene is null");
    }
    auto local_site_id = physics_scene.remote_scene_->local_site_id();
    if (!any(transmitted_fields & RigidBodyTransmittedFields::INITIAL) ||
        (remote_object_id.site_id == local_site_id) ||
        (lifetime_status == ObjectLifetimeStatus::DELETED))
    {
        if (any(verbosity & IoVerbosity::METADATA)) {
            linfo() << "RemoteRigidBodyVehicle: Not creating " << remote_object_id <<
                ", initial " << (int)any(transmitted_fields & RigidBodyTransmittedFields::INITIAL) <<
                ", exists " << (int)(lifetime_status == ObjectLifetimeStatus::EXISTS);
        }
        return nullptr;
    }
    #ifdef WITHOUT_GRAPHICS
    initial[VehicleParameters::if_with_graphics] = false;
    #endif
    auto initial_view = JsonView{ initial };
    auto node = make_unique_scene_node(
        fixed_zeros<ScenePos, 3>(), // position
        fixed_zeros<SceneDir, 3>(), // rotation
        1.f,                        // scale
        physics_scene.dynamic_world_.try_get_time(),
        PoseInterpolationMode::ENABLED,
        SceneNodeDomain::RENDER | SceneNodeDomain::PHYSICS,
        ViewableRemoteObject::all());
    auto pnode = node.ref(CURRENT_SOURCE_LOCATION);
    std::string node_suffix = initial_view.at<std::string>(VehicleParameters::suffix);
    VariableAndHash<std::string> node_name;
    auto let = nlohmann::json::object();
    [&](){
        switch (type) {
        case RemoteSceneObjectType::RIGID_BODY_CAR:
            node_name = VariableAndHash<std::string>{"car_node" + node_suffix};
            return;
        case RemoteSceneObjectType::RIGID_BODY_AVATAR:
            node_name = VariableAndHash<std::string>{"human_node" + node_suffix};
            let[VehicleParameters::suffix] = node_suffix;
            return;
        case RemoteSceneObjectType::REMOTE_USERS:
        case RemoteSceneObjectType::PLAYER:
        case RemoteSceneObjectType::COUNTDOWN:
        case RemoteSceneObjectType::GAME_STATISTICS:
            throw std::runtime_error("RemoteRigidBodyVehicle: Unexpected object type");
        }
        throw std::runtime_error("RemoteRigidBodyVehicle: Unknown scene object type");
    }();
    physics_scene.scene_.add_root_node(
        node_name,
        std::move(node),
        RenderingDynamics::MOVING,
        RenderingStrategies::OBJECT);
    [&](){
        switch (type) {
        case RemoteSceneObjectType::RIGID_BODY_CAR:
            // CreateGenericCar(physics_scene).execute(initial);
            {
                auto command = nlohmann::json{
                    {"without", {"asset_id"}},
                    {"playback", "remote.vehicle.create_$asset_id"}
                };
                physics_scene
                .macro_line_executor_
                .inserted_block_arguments(initial)(command, nullptr);
            }
            return;
        case RemoteSceneObjectType::RIGID_BODY_AVATAR:
            CreateGenericAvatar(
                physics_scene,
                physics_scene
                .macro_line_executor_
                .inserted_block_arguments(std::move(let))).execute(initial_view);
            return;
        case RemoteSceneObjectType::REMOTE_USERS:
        case RemoteSceneObjectType::PLAYER:
        case RemoteSceneObjectType::COUNTDOWN:
        case RemoteSceneObjectType::GAME_STATISTICS:
            throw std::runtime_error("RemoteRigidBodyVehicle: Unexpected object type");
        }
        throw std::runtime_error("RemoteRigidBodyVehicle: Unknown scene object type");
    }();
    auto rb = get_rigid_body_vehicle(pnode.get(), CURRENT_SOURCE_LOCATION);
    rb->flags_ = flags;
    if (!is_subset(rb->flags_local_, RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_POSITION_OR_VELOCITY)) {
        throw std::runtime_error("RemoteRigidBodyVehicle: Not waiting for initial position and velocity after spawn");
    }
    rb->remote_object_id_ = remote_object_id;
    if (!owner_site_id.has_value()) {
        throw std::runtime_error("Owner site ID not set");
    }
    rb->owner_site_id_.emplace(*owner_site_id);
    proxy_objects_caches.add(sender_site_id, remote_object_id, std::move(cache));
    return {
        global_object_pool.create<RemoteRigidBodyVehicle>(
            CURRENT_SOURCE_LOCATION,
            verbosity,
            type,
            remote_object_id,
            std::move(initial),
            std::move(node_suffix),
            rb.set_loc(CURRENT_SOURCE_LOCATION),
            DanglingBaseClassRef<PhysicsScene>{physics_scene, CURRENT_SOURCE_LOCATION}),
        CURRENT_SOURCE_LOCATION};
}

std::string RemoteRigidBodyVehicle::name() const {
    return rb_->name();
}

int32_t RemoteRigidBodyVehicle::priority() const {
    return RemoteSceneObjectPriority::RIGID_BODY_VEHICLE;
}

uint32_t RemoteRigidBodyVehicle::full_transmission_mask() const {
    return FullTransmissionMask::RIGID_BODY_VEHICLE;
}

uint32_t RemoteRigidBodyVehicle::full_retransmission_age(
    RemoteSiteId receiver_site_id,
    ProxyObjectsCaches& proxy_objects_caches) const
{
    return 0;
}

void RemoteRigidBodyVehicle::read(
    BinaryBitwiseWordsReader& reader,
    RemoteSiteId sender_site_id,
    const RemoteObjectId& remote_object_id,
    ProxyTasks proxy_tasks,
    TransmittedFields transmitted_fields,
    ProxyObjectsCaches& proxy_objects_caches,
    const IncrementalVersionsRead& versions,
    TransmissionHistoryReader& transmission_history_reader)
{
    if (rb_ == nullptr) {
        throw std::runtime_error("RemoteRigidBodyVehicle::read: Rigid body is destroyed");
    }
    if (rb_->scene_node_ == nullptr) {
        throw std::runtime_error("RemoteRigidBodyVehicle::read: Scene node is destroyed");
    }
    auto type = reader.read_binary<RemoteSceneObjectType>("scene object type");
    if (type != type_) {
        throw std::runtime_error("RemoteRigidBodyVehicle::read: Unexpected scene object type");
    }
    if (any(transmitted_fields & RigidBodyTransmittedFields::INITIAL)) {
        [&](){
            switch (type_) {
            case RemoteSceneObjectType::RIGID_BODY_CAR:
                reader.read_string<StringLengthType>("asset_id");
                reader.read_string<StringLengthType>("suffix");
                reader.read_bool_bit("if_car_body_renderable_style");
                reader.read_bool_bit("if_damageable");
                reader.read_bool_bit("parking_brake_pulled");
                reader.read_binary<EFixedArray<float, 3>>("color");
                reader.read_binary<EFixedArray<float, 3>>("velocity");
                reader.read_binary<EFixedArray<float, 3>>("angular_velocity");
                reader.read_binary<float>("velocity_error_std");
                reader.read_binary<float>("error_alpha");
                reader.read_binary<float>("yaw_error_std");
                reader.read_binary<float>("pitch_error_std");
                return;
            case RemoteSceneObjectType::RIGID_BODY_AVATAR:
                reader.read_string<StringLengthType>("asset_id");
                reader.read_string<StringLengthType>("suffix");
                reader.read_bool_bit("if_human_style");
                reader.read_bool_bit("if_damageable");
                reader.read_bool_bit("parking_brake_pulled");
                reader.read_binary<EFixedArray<float, 3>>("color");
                reader.read_binary<EFixedArray<float, 3>>("velocity");
                reader.read_binary<EFixedArray<float, 3>>("angular_velocity");
                reader.read_binary<float>("velocity_error_std");
                reader.read_binary<float>("error_alpha");
                reader.read_binary<float>("locked_on_angle");
                reader.read_binary<float>("yaw_error_std");
                reader.read_binary<float>("pitch_error_std");
                reader.read_binary<float>("pitch_min");
                reader.read_binary<float>("pitch_max");
                reader.read_binary<float>("dpitch_max");
                reader.read_binary<float>("dyaw_max");
                reader.read_binary<float>("steering_multiplier");
                reader.read_string<StringLengthType>("animation_resource_wo_gun");
                reader.read_string<StringLengthType>("animation_resource_w_gun");
                reader.read_binary<float>("y_fov");
                reader.read_binary<float>("near_plane");
                reader.read_binary<float>("far_plane");
                reader.read_binary<bool>("with_gun");
                return;
            case RemoteSceneObjectType::REMOTE_USERS:
            case RemoteSceneObjectType::PLAYER:
            case RemoteSceneObjectType::COUNTDOWN:
            case RemoteSceneObjectType::GAME_STATISTICS:
                throw std::runtime_error("RemoteRigidBodyVehicle: Unexpected object type");
            }
            throw std::runtime_error("RemoteRigidBodyVehicle: Unknown scene object type");
        }();
    }
    bool has_location;
    FixedArray<ScenePos, 3> position = uninitialized;
    FixedArray<SceneDir, 3> rotation = uninitialized;
    std::optional<RemoteTimeCount>* old_remote_time = nullptr;
    Quaternion<SceneDir>* old_remote_r = nullptr;
    FixedArray<ScenePos, 3>* old_remote_t = nullptr;
    [&](){
        switch (type) {
        case RemoteSceneObjectType::RIGID_BODY_CAR:
            {
                auto& vcache = proxy_objects_caches.get_or_create<VehicleRemoteRigidBodyVehicleCache>(sender_site_id, remote_object_id);
                auto location = read_vehicle_location(vcache, reader, versions);
                if (location.has_value()) {
                    position = location->T;
                    rotation = location->r;
                }
                has_location = location.has_value();
                old_remote_time = &vcache.old_remote_time;
                old_remote_r = &vcache.old_remote_r;
                old_remote_t = &vcache.old_remote_t;
            }
            return;
        case RemoteSceneObjectType::RIGID_BODY_AVATAR:
            {
                auto& vcache = proxy_objects_caches.get_or_create<AvatarRemoteRigidBodyVehicleCache>(sender_site_id, remote_object_id);
                auto location = read_vehicle_location(vcache, reader, versions);
                if (location.has_value()) {
                    position = location->T;
                    rotation = {0.f, location->r1, 0.f};
                }
                has_location = location.has_value();
                old_remote_time = &vcache.old_remote_time;
                old_remote_r = &vcache.old_remote_r;
                old_remote_t = &vcache.old_remote_t;
            }
            return;
        case RemoteSceneObjectType::REMOTE_USERS:
        case RemoteSceneObjectType::PLAYER:
        case RemoteSceneObjectType::COUNTDOWN:
        case RemoteSceneObjectType::GAME_STATISTICS:
            throw std::runtime_error("RemoteRigidBodyVehicle: Unexpected object type");
        }
        throw std::runtime_error("RemoteRigidBodyVehicle: Unknown scene object type");
    }();
    if (has_location) {
        if (!all(isfinite(position)) || !all(abs(position) < 1.1e3 * kilo * meters)) {
            throw std::runtime_error((std::stringstream() <<
                "Remote rigid body \"" << rb_->name() << "\" position out of bounds: " << position).str());
        }
        if (!all(isfinite(rotation)) || !all(abs(rotation) < 1.1f * (float)M_PI)) {
            throw std::runtime_error((std::stringstream() <<
                "Remote rigid body \"" << rb_->name() << "\" rotation out of bounds: " << rotation).str());
        }
    }
    auto flags = reader.read_bits<RigidBodyVehicleFlags>(RIGID_BODY_VEHICLE_FLAGS_NBITS, "rigid body flags");
    if (any(transmitted_fields & RigidBodyTransmittedFields::OWNERSHIP)) {
        rb_->owner_site_id_.emplace(reader.read_binary<RemoteSiteId>("owner_site_id"));
    }
    if (remote_end_check_enabled()) {
        auto end = reader.read_binary<RemoteSceneObjectType>("inverted scene object type");
        if (end != ~type_) {
            throw std::runtime_error("Invalid rigid body vehicle end (1)");
        }
    }
    if (physics_scene_->remote_scene_ == nullptr) {
        throw std::runtime_error("RemoteRigidBodyVehicle: Remote scene is null");
    }
    if (!rb_->owner_site_id_.has_value()) {
        throw std::runtime_error("RemoteRigidBodyVehicle: Owner site ID not set");
    }
    auto privileges = RemotePrivileges{
        proxy_tasks,
        physics_scene_->remote_scene_->local_site_id(),
        sender_site_id,
        *rb_->owner_site_id_};
    auto pf = PositionFlags::NONE;
    if (has_location) {
        // Compare scene node position, not rigid body, in
        // case multiple datagrams are received in one time step.
        if ((sum(squared(rb_->scene_node_->absolute_model_matrix().t - position)) > squared(REMOTE_INTERPOLATION_JUMP_DISTANCE)) ||
            rb_->scene_node_->transformation_history_empty())
        {
            pf |= PositionFlags::POSITION_CONTAINS_JUMP;
        }
    } else {
        pf |= PositionFlags::POSITION_IS_INCOMPLETE;
    }
    if (privileges.is_server_local) {
        if (rb_->is_deactivated_avatar()) {
            pf |= PositionFlags::IS_DEACTIVATED_AVATAR;
        }
    } else {
        if (any(flags & RigidBodyVehicleFlags::IS_DEACTIVATED_AVATAR)) {
            pf |= PositionFlags::IS_DEACTIVATED_AVATAR;
        }
        if (rb_->is_deactivated_avatar() && !any(flags & RigidBodyVehicleFlags::IS_DEACTIVATED_AVATAR)) {
            pf |= PositionFlags::IS_REMOTELY_ACTIVATED_AVATAR;
        }
    }
    if (any(rb_->flags_local_ & RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_POSITION)) {
        pf |= PositionFlags::WAITING_FOR_POSITION;
    }
    if (any(rb_->flags_local_ & RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_VELOCITY)) {
        pf |= PositionFlags::WAITING_FOR_VELOCITY;
    }
    auto pp = privileges.position(pf);
    if (any(verbosity_ & IoVerbosity::METADATA)) {
        linfo() <<
            "lc " << (int)has_location <<
            ", i " << (int)pp.invalidate_transformation_history <<
            ", po " << (int)pp.update_position <<
            ", ph " << (int)pp.update_physics <<
            ", sl " << (int)privileges.is_server_local <<
            ", lo " << (int)privileges.is_owner_local <<
            ", so " << (int)privileges.is_owner_sender;
    }
    if (pp.invalidate_transformation_history) {
        assert_true(has_location);
        assert_true(pp.update_position);
        if (pp.update_physics) {
            rb_->scene_node_->set_absolute_pose(
                position,
                rotation,
                1.f,
                SceneTime::initial(physics_scene_->dynamic_world_.get_time()));
            // Notify child nodes with absolute movables (e.g. wheels)
            rb_->scene_node_->clear_transformation_history();
            rb_->flags_local_ &= ~RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_POSITION;
            if (!privileges.is_server_local) {
                rb_->flags_local_ |= RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_VELOCITY;
            }
        } else if (!privileges.is_server_local) {
            rb_->flags_local_ |= RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_POSITION_OR_VELOCITY;
        }
        old_remote_time->reset();
    }
    if (pp.update_position) {
        if (pp.update_physics && any(rb_->flags_local_ & RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_POSITION)) {
            throw std::runtime_error("Attempt to update vehicle velocity without position");
        }
        assert_true(has_location);
        auto q_new = Quaternion<SceneDir>::from_tait_bryan_angles(rotation);
        if (pp.update_physics) {
            assert_true(old_remote_r != nullptr);
            assert_true(old_remote_t != nullptr);
            assert_true(old_remote_time != nullptr);
            auto fake_old_remote_time = old_remote_time->has_value()
                ? **old_remote_time
                : transmission_history_reader.remote_time();
            auto dt_count = minus_modulo(transmission_history_reader.remote_time(), fake_old_remote_time);
            if (dt_count < 0) {
                throw std::runtime_error((std::stringstream() <<
                    "New remote time (" << (transmission_history_reader.remote_time() + 0) <<
                    ") is below old remote time (" << (fake_old_remote_time + 0) << ')').str());
            }
            FixedArray<SceneDir, 3> v_com = uninitialized;
            FixedArray<SceneDir, 3> w = uninitialized;
            auto dt = dt_count * REMOTE_TIME_UNIT;
            if (dt < 1 * milli * seconds) {
                v_com = rb_->rbp_.v_com_;
                w = rb_->rbp_.w_;
            } else {
                assert_true(!std::isnan(old_remote_r->s));
                assert_true(!any(isnan(old_remote_r->v)));
                assert_true(!any(isnan(*old_remote_t)));
                v_com = (position - *old_remote_t).casted<float>() / dt;
                auto q_diff = q_new * old_remote_r->inverse();
                // Enforce shortest path
                if (q_diff.s < 0) { 
                    q_diff = -q_diff;
                }
                w = q_diff.axis_angle().w() / dt;
            }
            assert_true(has_location);
            float relaxation = (pp.invalidate_transformation_history || (dt == 0))
                ? 1.f
                : (1.f - std::pow(0.5f, dt / REMOTE_INTERPOLATION_HALFLIFE));
            float dt_min = physics_scene_->physics_engine_.config().dt_min();
            rb_->rbp_.set_pose(tait_bryan_angles_2_matrix(rotation), position, relaxation, CURRENT_SOURCE_LOCATION);
            rb_->rbp_.set_v_com(v_com, dt_min, relaxation, CURRENT_SOURCE_LOCATION);
            rb_->rbp_.set_w(w, dt_min, relaxation, CURRENT_SOURCE_LOCATION);
            rb_->flags_local_ &= ~RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_VELOCITY;
        }
        *old_remote_r = q_new;
        *old_remote_t = position;
        old_remote_time->emplace(transmission_history_reader.remote_time());
    } else {
        old_remote_time->reset();
    }
    if (!privileges.is_server_local) {
        rb_->flags_ = flags;
    }
}

void RemoteRigidBodyVehicle::write(
    BinaryBitwiseWordsWriter& writer,
    RemoteSiteId receiver_site_id,
    const RemoteObjectId& remote_object_id,
    ProxyTasks proxy_tasks,
    KnownFields known_fields,
    ProxyObjectsCaches& proxy_objects_caches,
    const IncrementalVersionsWrite& versions,
    TransmissionHistoryWriter& transmission_history_writer)
{
    if (rb_ == nullptr) {
        throw std::runtime_error("RemoteRigidBodyVehicle::write: Rigid body is destroyed");
    }
    auto transmitted_fields = TransmittedFields::NONE;
    transmitted_fields |= RigidBodyTransmittedFields::NONZERO;
    if (known_fields == KnownFields::NONE) {
        transmitted_fields |= RigidBodyTransmittedFields::INITIAL;
    }
    if (any(proxy_tasks & ProxyTasks::SEND_OWNERSHIP)) {
        transmitted_fields |= RigidBodyTransmittedFields::OWNERSHIP;
    }
    transmission_history_writer.write_remote_object_id(writer, remote_object_id, transmitted_fields);
    writer.write_binary(type_, "rigid body vehicle");
    if (any(transmitted_fields & RigidBodyTransmittedFields::INITIAL)) {
        JsonView jv{initial_};
        [&](){
            switch (type_) {
            case RemoteSceneObjectType::RIGID_BODY_CAR:
                writer.write_string<StringLengthType>(jv.at<std::string>(CarParameters::asset_id), "asset_id");
                writer.write_string<StringLengthType>(jv.at<std::string>(CarParameters::suffix), "suffix");
                writer.write_bool_bit(jv.at<bool>(CarParameters::if_car_body_renderable_style), "if_car_body_renderable_style");
                writer.write_bool_bit(jv.at<bool>(CarParameters::if_damageable), "if_damageable");
                writer.write_bool_bit(jv.at<bool>(CarParameters::parking_brake_pulled), "parking_brake_pulled");
                writer.write_binary(jv.at<EFixedArray<float, 3>>(CarParameters::color), "color");
                writer.write_binary(jv.at<EFixedArray<float, 3>>(CarParameters::velocity), "velocity");
                writer.write_binary(jv.at<EFixedArray<float, 3>>(CarParameters::angular_velocity), "angular_velocity");
                writer.write_binary(jv.at<float>(CarParameters::velocity_error_std), "velocity_error_std");
                writer.write_binary(jv.at_non_null<float>(CarParameters::error_alpha, 1.f), "error_alpha");
                writer.write_binary(jv.at<float>(CarParameters::yaw_error_std), "yaw_error_std");
                writer.write_binary(jv.at<float>(CarParameters::pitch_error_std), "pitch_error_std");
                return;
            case RemoteSceneObjectType::RIGID_BODY_AVATAR:
                writer.write_string<StringLengthType>(jv.at<std::string>(AvatarParameters::asset_id), "asset_id");
                writer.write_string<StringLengthType>(jv.at<std::string>(AvatarParameters::suffix), "suffix");
                writer.write_bool_bit(jv.at<bool>(AvatarParameters::if_human_style), "if_car_body_renderable_style");
                writer.write_bool_bit(jv.at<bool>(AvatarParameters::if_damageable), "if_damageable");
                writer.write_bool_bit(jv.at<bool>(AvatarParameters::parking_brake_pulled), "parking_brake_pulled");
                writer.write_binary(jv.at<EFixedArray<float, 3>>(AvatarParameters::color), "color");
                writer.write_binary(jv.at<EFixedArray<float, 3>>(AvatarParameters::velocity), "velocity");
                writer.write_binary(jv.at<EFixedArray<float, 3>>(AvatarParameters::angular_velocity), "angular_velocity");
                writer.write_binary(jv.at<float>(AvatarParameters::velocity_error_std), "velocity_error_std");
                writer.write_binary(jv.at_non_null<float>(AvatarParameters::error_alpha, 1.f), "error_alpha");
                writer.write_binary(jv.at<float>(AvatarParameters::locked_on_angle), "locked_on_angle");
                writer.write_binary(jv.at<float>(AvatarParameters::yaw_error_std), "yaw_error_std");
                writer.write_binary(jv.at<float>(AvatarParameters::pitch_error_std), "pitch_error_std");
                writer.write_binary(jv.at<float>(AvatarParameters::pitch_min), "pitch_min");
                writer.write_binary(jv.at<float>(AvatarParameters::pitch_max), "pitch_max");
                writer.write_binary(jv.at<float>(AvatarParameters::dpitch_max), "dpitch_max");
                writer.write_binary(jv.at<float>(AvatarParameters::dyaw_max), "dyaw_max");
                writer.write_binary(jv.at<float>(AvatarParameters::steering_multiplier), "steering_multiplier");
                writer.write_string<StringLengthType>(jv.at<std::string>(AvatarParameters::animation_resource_wo_gun), "animation_resource_wo_gun");
                writer.write_string<StringLengthType>(jv.at<std::string>(AvatarParameters::animation_resource_w_gun), "animation_resource_w_gun");
                writer.write_binary(jv.at<float>(AvatarParameters::y_fov), "y_fov");
                writer.write_binary(jv.at<float>(AvatarParameters::near_plane), "near_plane");
                writer.write_binary(jv.at<float>(AvatarParameters::far_plane), "far_plane");
                writer.write_binary(jv.at<bool>(AvatarParameters::with_gun), "with_gun");
                return;
            case RemoteSceneObjectType::REMOTE_USERS:
            case RemoteSceneObjectType::PLAYER:
            case RemoteSceneObjectType::COUNTDOWN:
            case RemoteSceneObjectType::GAME_STATISTICS:
                throw std::runtime_error("RemoteRigidBodyVehicle: Unexpected object type");
            }
            throw std::runtime_error("RemoteRigidBodyVehicle: Unknown scene object type");
        }();
    }
    [&](){
        switch (type_) {
        case RemoteSceneObjectType::RIGID_BODY_CAR:
            {
                auto& vcache = proxy_objects_caches.get_or_create<VehicleRemoteRigidBodyVehicleCache>(receiver_site_id, remote_object_id);
                if (any(rb_->flags_local_ & RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_POSITION)) {
                    if (any(verbosity_ & IoVerbosity::METADATA)) {
                        linfo() << "Waiting for initial car position, writing dummy positions";
                    }
                    write_dummy_vehicle_location(vcache, writer, verbosity_);
                } else {
                    auto location = Vehicle::VehicleLocation{
                        .T = rb_->rbp_.abs_position(),
                        .r = matrix_2_tait_bryan_angles(rb_->rbp_.rotation_),
                    };
                    write_vehicle_location(vcache, writer, location, versions, verbosity_);
                }
            }
            return;
        case RemoteSceneObjectType::RIGID_BODY_AVATAR:
            {
                auto& vcache = proxy_objects_caches.get_or_create<AvatarRemoteRigidBodyVehicleCache>(receiver_site_id, remote_object_id);
                if (any(rb_->flags_local_ & RigidBodyVehicleFlagsLocal::WAITING_FOR_INITIAL_POSITION)) {
                    if (any(verbosity_ & IoVerbosity::METADATA)) {
                        linfo() << "Waiting for initial avatar position, writing dummy positions";
                    }
                    write_dummy_vehicle_location(vcache, writer, verbosity_);
                } else {
                    auto location = Avatar::VehicleLocation{
                        .T = rb_->rbp_.abs_position(),
                        .r1 = z_to_yaw(rb_->rbp_.rotation_.column(2)),
                    };
                    write_vehicle_location(vcache, writer, location, versions, verbosity_);
                }
            }
            return;
        case RemoteSceneObjectType::REMOTE_USERS:
        case RemoteSceneObjectType::PLAYER:
        case RemoteSceneObjectType::COUNTDOWN:
        case RemoteSceneObjectType::GAME_STATISTICS:
            throw std::runtime_error("RemoteRigidBodyVehicle: Unexpected object type");
        }
        throw std::runtime_error("RemoteRigidBodyVehicle: Unknown scene object type");
    }();
    writer.write_bits(rb_->flags_, RIGID_BODY_VEHICLE_FLAGS_NBITS, "rigid body flags");
    if (any(transmitted_fields & RigidBodyTransmittedFields::OWNERSHIP)) {
        if (!rb_->owner_site_id_.has_value()) {
            throw std::runtime_error("Owner site ID not set");
        }
        writer.write_binary(*rb_->owner_site_id_, "owner site ID");
    }
    if (remote_end_check_enabled()) {
        writer.write_binary(~type_, "inverted rigid body vehicle");
    }
    writer.flush_partial("flush rigid body vehicle");
}

DanglingBaseClassRef<RigidBodyVehicle> RemoteRigidBodyVehicle::rb() {
    if (rb_ == nullptr) {
        throw std::runtime_error("RemoteRigidBodyVehicle::rb: Rigid body is destroyed");
    }
    return *rb_;
}

const std::string& RemoteRigidBodyVehicle::node_suffix() const {
    return node_suffix_;
}
