#pragma once
#include <Mlib/Geometry/Primitives/Bvh.hpp>
#include <Mlib/Hashing/Variable_And_Hash.hpp>
#include <Mlib/Map/String_With_Hash_Unordered_Map.hpp>
#include <Mlib/Math/Transformation/Quaternion_Series.hpp>
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Memory/Destruction_Functions.hpp>
#include <Mlib/Memory/Destruction_Notifier.hpp>
#include <Mlib/Memory/Destruction_Observers.hpp>
#include <Mlib/Memory/Memory.hpp>
#include <Mlib/Memory/Shared_Ptrs.hpp>
#include <Mlib/Misc/Object.hpp>
#include <Mlib/Os/Threads/Recursive_Shared_Mutex.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <Mlib/Scene_Graph/Elements/Color_Style.hpp>
#include <Mlib/Scene_Graph/Instances/Billboard_Container.hpp>
#include <Mlib/Scene_Graph/Interpolation.hpp>
#include <Mlib/Scene_Graph/Pose_Interpolation_Mode.hpp>
#include <Mlib/Scene_Graph/Remote_User_Filter.hpp>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iosfwd>
#include <map>
#include <memory>
#include <optional>
#include <unordered_set>

namespace Mlib {

template <class TData, size_t tndim>
class ExtremalAxisAlignedBoundingBox;
template <class TPos, size_t tndim>
class ExtremalBoundingSphere;

struct ListsOfBlended;
struct SceneGraphConfig;
struct RenderConfig;
class Scene;
class SceneNode;
enum class AnimationStateAlreadyExistsBehavior;
struct AnimationState;
class AnimationStateUpdater;
class SceneNodeResources;
class Renderable;
class IParticleRenderer;
class IRenderableScene;
class INodeHider;
class IAbsoluteMovable;
class Camera;
class INodeModifier;
class IRelativeMovable;
class IAbsoluteObserver;
class IDynamicLights;
struct Light;
struct Skidmark;
enum class ExternalRenderPassType: uint32_t;
enum class RenderableFilter: uint32_t;
struct RenderedSceneDescriptor;
struct ExternalRenderPass;
template <class TPos>
class ColoredVertexArray;
class SmallInstancesQueues;
class LargeInstancesQueue;
class Blended;
template <class T>
struct Bijection;
class SceneTime;

struct SceneNodeBone {
    VariableAndHash<std::string> name;
    float smoothness;
    float rotation_strength;
};

enum class SceneNodeDomain {
    NONE = 0,
    RENDER = 1 << 0,
    PHYSICS = 1 << 1
};

inline bool any(SceneNodeDomain d) {
    return d != SceneNodeDomain::NONE;
}

inline SceneNodeDomain operator & (SceneNodeDomain a, SceneNodeDomain b) {
    return (SceneNodeDomain)((int)a & (int)b);
}

inline SceneNodeDomain operator | (SceneNodeDomain a, SceneNodeDomain b) {
    return (SceneNodeDomain)((int)a | (int)b);
}

enum class SceneNodeState {
    DETACHED,
    STATIC,
    DYNAMIC
};

enum class SceneNodeVisibility {
    VISIBLE,
    INVISIBLE
};

enum class ChildParentState {
    PARENT_NOT_SET,
    PARENT_ALREADY_SET
};

enum class ShutdownPhase {
    NONE,
    IN_PROGRESS,
    FINISHED
};

struct SceneNodeInstances {
    using SmallInstances = GenericBvh<CompressedScenePos, 3, BillboardContainer>;

    std::optional<VariableAndHash<std::string>> global_name;
    std::unique_ptr<SceneNode> scene_node;
    CompressedScenePos max_center_distance;
    SmallInstances small_instances;
    std::list<PositionAndYAngleAndBillboardId<CompressedScenePos>> large_instances;
    mutable SafeAtomicSharedMutex mutex;
};

struct SceneNodeChild {
    std::optional<VariableAndHash<std::string>> global_name;
    std::unique_ptr<SceneNode> scene_node;
};

enum class PhysicsMaterial: uint32_t;
enum class RenderingStrategies;

class RenderableWithStyle;

class SceneNode final: public virtual DestructionNotifier, public virtual DanglingBaseClass {
    template <class TAbsoluteMovable>
    friend class AbsoluteMovableSetter;
    SceneNode(const SceneNode& other) = delete;
    SceneNode& operator = (const SceneNode& other) = delete;
public:
    explicit SceneNode(
        PoseInterpolationMode interpolation_mode = PoseInterpolationMode::ENABLED,
        SceneNodeDomain domain = SceneNodeDomain::RENDER | SceneNodeDomain::PHYSICS,
        const ViewableRemoteObject& remote_viewable = ViewableRemoteObject::all());
    SceneNode(
        const FixedArray<ScenePos, 3>& position,
        const FixedArray<float, 3>& rotation,
        float scale,
        std::optional<std::chrono::steady_clock::time_point> time,
        PoseInterpolationMode interpolation_mode = PoseInterpolationMode::ENABLED,
        SceneNodeDomain domain = SceneNodeDomain::RENDER | SceneNodeDomain::PHYSICS,
        const ViewableRemoteObject& remote_viewable = ViewableRemoteObject::all());
    virtual ~SceneNode() override;
    virtual void shutdown();
    ShutdownPhase shutdown_phase() const;

    void set_absolute_movable(DanglingBaseClassRef<IAbsoluteMovable> absolute_movable);
    DanglingBaseClassRef<IAbsoluteMovable> get_absolute_movable(SourceLocation loc) const;
    bool has_absolute_movable() const;
    void clear_absolute_movable();

    DanglingBaseClassRef<IRelativeMovable> get_relative_movable(SourceLocation loc) const;
    void set_relative_movable(const observer_ptr<IRelativeMovable, SceneNode&>& relative_movable);
    bool has_relative_movable() const;
    void clear_relative_movable();

    DanglingBaseClassRef<INodeModifier> get_node_modifier(SourceLocation loc) const;
    bool has_node_modifier() const;
    void set_node_modifier(std::unique_ptr<INodeModifier>&& node_modifier);

    bool has_absolute_observer() const;
    DanglingBaseClassRef<IAbsoluteObserver> get_absolute_observer() const;
    void set_absolute_observer(const DanglingBaseClassRef<IAbsoluteObserver>& absolute_observer);

    bool has_sticky_absolute_observer() const;

    DanglingBaseClassRef<IAbsoluteObserver> get_sticky_absolute_observer() const;
    void set_sticky_absolute_observer(const DanglingBaseClassRef<IAbsoluteObserver>& sticky_absolute_observer);

    bool contains_node_hider(
        const DanglingBaseClassPtr<IRenderableScene>& renderable_scene,
        const DanglingBaseClassRef<INodeHider>& node_hider) const;
    void insert_node_hider(
        const DanglingBaseClassPtr<IRenderableScene>& renderable_scene,
        const DanglingBaseClassRef<INodeHider>& node_hider);
    void remove_node_hider(
        const DanglingBaseClassPtr<IRenderableScene>& renderable_scene,
        const DanglingBaseClassRef<INodeHider>& node_hider);
    void add_renderable(
        const VariableAndHash<std::string>& name,
        const std::shared_ptr<const Renderable>& renderable);
    void set_particle_renderer(
        const VariableAndHash<std::string>& name,
        std::shared_ptr<IParticleRenderer> particle_renderer);
    std::shared_ptr<IParticleRenderer> get_particle_renderer() const;
    void add_child(
        const VariableAndHash<std::string>& name,
        std::unique_ptr<SceneNode>&& node,
        const std::optional<VariableAndHash<std::string>>& global_name = std::nullopt,
        ChildParentState = ChildParentState::PARENT_NOT_SET);
    void set_parent(DanglingBaseClassRef<SceneNode> parent);
    bool has_parent() const;
    DanglingBaseClassRef<SceneNode> parent();
    DanglingBaseClassRef<const SceneNode> parent() const;
    void clear_renderable_instance(const VariableAndHash<std::string>& name);
    void clear_absolute_observer();
    void clear_sticky_absolute_observer();
    void clear();
    DanglingBaseClassRef<SceneNode> get_child(const VariableAndHash<std::string>& name);
    DanglingBaseClassRef<const SceneNode> get_child(const VariableAndHash<std::string>& name) const;
    void remove_local_child(const VariableAndHash<std::string>& name);
    void remove_global_child(const VariableAndHash<std::string>& name);
    bool contains_child(const VariableAndHash<std::string>& name) const;
    void add_aggregate_child(
        const VariableAndHash<std::string>& name,
        std::unique_ptr<SceneNode>&& node,
        const std::optional<VariableAndHash<std::string>>& global_name = std::nullopt,
        ChildParentState child_parent_state =  ChildParentState::PARENT_NOT_SET);
    void add_instances_child(
        const VariableAndHash<std::string>& name,
        std::unique_ptr<SceneNode>&& node,
        const std::optional<VariableAndHash<std::string>>& global_name = std::nullopt,
        ChildParentState child_parent_state =  ChildParentState::PARENT_NOT_SET);
    void add_instances_position(
        const VariableAndHash<std::string>& name,
        const FixedArray<CompressedScenePos, 3>& position,
        float yangle,
        BillboardId billboard_id);
    void optimize_instances_search_time(std::ostream& ostr) const;
    bool has_camera() const;
    void set_camera(std::unique_ptr<Camera>&& camera);
    DanglingBaseClassRef<Camera> get_camera(SourceLocation loc) const;
    DanglingBaseClassPtr<Camera> try_get_camera(SourceLocation loc) const;
    void add_light(std::shared_ptr<Light> light);
    void add_skidmark(std::shared_ptr<Skidmark> skidmark);
    bool visit_all(
        const TransformationMatrix<float, ScenePos, 3>& parent_m,
        const std::function<bool(
            const TransformationMatrix<float, ScenePos, 3>& m,
            const StringWithHashUnorderedMap<std::shared_ptr<RenderableWithStyle>>& renderables)>& func) const;
    void move(
        const TransformationMatrix<float, ScenePos, 3>& v,
        float dt,
        const SceneTime& time,
        SceneNodeResources* scene_node_resources,
        const AnimationState* animation_state);
    PhysicsMaterial physics_attributes() const;
    RenderingStrategies rendering_strategies() const;
    bool requires_render_pass(ExternalRenderPassType render_pass) const;
    void render(
        const FixedArray<ScenePos, 4, 4>& parent_mvp,
        const TransformationMatrix<float, ScenePos, 3>& parent_m,
        const TransformationMatrix<float, ScenePos, 3>& iv,
        const DanglingBaseClassPtr<const SceneNode>& camera_node,
        const IDynamicLights* dynamic_lights,
        const std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<Light>>>& lights,
        const std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<Skidmark>>>& skidmarks,
        ListsOfBlended& blended,
        const RenderConfig& render_config,
        const SceneGraphConfig& scene_graph_config,
        const RenderedSceneDescriptor& frame_id,
        const std::shared_ptr<const AnimationState>& animation_state,
        const std::list<std::shared_ptr<const ColorStyle>>& color_styles,
        SceneNodeVisibility visibility = SceneNodeVisibility::VISIBLE) const;
    void append_sorted_aggregates_to_queue(
        const FixedArray<ScenePos, 4, 4>& parent_mvp,
        const TransformationMatrix<float, ScenePos, 3>& parent_m,
        const FixedArray<ScenePos, 3>& offset,
        std::list<std::pair<float, std::shared_ptr<ColoredVertexArray<float>>>>& aggregate_queue,
        const SceneGraphConfig& scene_graph_config,
        const ExternalRenderPass& external_render_pass) const;
    void append_large_aggregates_to_queue(
        const TransformationMatrix<float, ScenePos, 3>& parent_m,
        const FixedArray<ScenePos, 3>& offset,
        std::list<std::shared_ptr<ColoredVertexArray<float>>>& aggregate_queue,
        const SceneGraphConfig& scene_graph_config) const;
    void append_small_instances_to_queue(
        const FixedArray<ScenePos, 4, 4>& parent_mvp,
        const TransformationMatrix<float, ScenePos, 3>& parent_m,
        const TransformationMatrix<float, ScenePos, 3>& iv,
        const FixedArray<ScenePos, 3>& offset,
        const PositionAndYAngleAndBillboardId<CompressedScenePos>& delta_pose,
        SmallInstancesQueues& instances_queues,
        const SceneGraphConfig& scene_graph_config,
        ExternalRenderPassType external_render_pass) const;
    void append_large_instances_to_queue(
        const FixedArray<ScenePos, 4, 4>& parent_mvp,
        const TransformationMatrix<float, ScenePos, 3>& parent_m,
        const FixedArray<ScenePos, 3>& offset,
        const PositionAndYAngleAndBillboardId<CompressedScenePos>& delta_pose,
        LargeInstancesQueue& instances_queue,
        const SceneGraphConfig& scene_graph_config,
        ExternalRenderPassType external_render_pass) const;
    void append_lights_to_queue(
        const TransformationMatrix<float, ScenePos, 3>& parent_m,
        std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<Light>>>& lights) const;
    void append_skidmarks_to_queue(
        const TransformationMatrix<float, ScenePos, 3>& parent_m,
        std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<Skidmark>>>& skidmarks) const;
    void append_physics_to_queue(
        const TransformationMatrix<float, ScenePos, 3>& parent_m,
        const PositionAndYAngleAndBillboardId<CompressedScenePos>& delta_pose,
        std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<ColoredVertexArray<float>>>>& float_queue,
        std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<ColoredVertexArray<CompressedScenePos>>>>& double_queue) const;
    const FixedArray<ScenePos, 3>& position() const;
    FixedArray<float, 3> rotation() const;
    float scale() const;
    void set_position(
        const FixedArray<ScenePos, 3>& position,
        const SceneTime& time);
    void set_rotation(
        const FixedArray<float, 3>& rotation,
        const SceneTime& time);
    void set_scale(float scale);
    void set_relative_pose(
        const FixedArray<ScenePos, 3>& position,
        const FixedArray<float, 3>& rotation,
        float scale,
        const SceneTime& time);
    void set_absolute_pose(
        const FixedArray<ScenePos, 3>& position,
        const FixedArray<float, 3>& rotation,
        float scale,
        const SceneTime& time);
    TransformationMatrix<float, ScenePos, 3> relative_model_matrix(std::chrono::steady_clock::time_point time = std::chrono::steady_clock::time_point()) const;
    TransformationMatrix<float, ScenePos, 3> absolute_model_matrix(std::chrono::steady_clock::time_point time = std::chrono::steady_clock::time_point()) const;
    TransformationMatrix<float, ScenePos, 3> relative_view_matrix(std::chrono::steady_clock::time_point time = std::chrono::steady_clock::time_point()) const;
    TransformationMatrix<float, ScenePos, 3> absolute_view_matrix(std::chrono::steady_clock::time_point time = std::chrono::steady_clock::time_point()) const;
    Bijection<TransformationMatrix<float, ScenePos, 3>> relative_bijection(
        std::chrono::steady_clock::time_point time = std::chrono::steady_clock::time_point()) const;
    Bijection<TransformationMatrix<float, ScenePos, 3>> absolute_bijection(
        std::chrono::steady_clock::time_point time = std::chrono::steady_clock::time_point()) const;
    FixedArray<float, 3> velocity(
        std::chrono::steady_clock::time_point time,
        std::chrono::steady_clock::duration dt) const;
    ExtremalAxisAlignedBoundingBox<CompressedScenePos, 3> relative_aabb() const;
    ExtremalBoundingSphere<CompressedScenePos, 3> relative_bounding_sphere(RenderableFilter filter) const;
    ScenePos max_center_distance2(BillboardId billboard_id) const;
    void print(std::ostream& ostr, size_t recursion_depth = 0) const;
    bool has_color_style(const VariableAndHash<std::string>& name) const;
    ColorStyle& color_style(const VariableAndHash<std::string>& name);
    const ColorStyle& color_style(const VariableAndHash<std::string>& name) const;
    void add_color_style(std::unique_ptr<ColorStyle>&& color_style);
    void set_animation_state(
        std::unique_ptr<AnimationState>&& animation_state,
        AnimationStateAlreadyExistsBehavior already_exists_behavior);
    void set_animation_state_updater(std::unique_ptr<AnimationStateUpdater>&& animation_state_updater);
    bool to_be_deleted(const SceneTime& time) const;
    void set_bone(const SceneNodeBone& bone);
    void set_periodic_animation(const VariableAndHash<std::string>& name);
    void set_aperiodic_animation(const VariableAndHash<std::string>& name);
    void set_scene_and_state(const DanglingBaseClassRef<Scene>& scene, SceneNodeState state);
    inline bool is_visible_for_user(const RemoteObserver& observer) const {
        return observer.can_see(remote_viewable_);
    }
    bool is_deactivated(uint32_t rec) const;
    SceneNodeState state() const;
    DanglingBaseClassRef<Scene> scene();
    DanglingBaseClassRef<const Scene> scene() const;
    void set_debug_message(std::string message);
    std::string debug_message() const;
    PoseInterpolationMode pose_interpolation_mode() const;
    SceneNodeDomain domain() const;
    void invalidate_transformation_history();
    bool transformation_history_invalidated() const;
    void clear_transformation_history();
    bool transformation_history_empty() const;
    mutable DestructionObservers<SceneNode&> clearing_observers;
    mutable DestructionObservers<SceneNode&> destruction_observers;
    mutable SharedPtrs clearing_pointers;
    mutable SharedPtrs destruction_pointers;
    mutable EarlyAndLateDestructionFunctions on_clear;
private:
    void clear_transformation_history(
        const TransformationMatrix<float, ScenePos, 3>& parent_m);
    void set_scene_and_state_unsafe(const DanglingBaseClassRef<Scene>& scene, SceneNodeState state);
    void setup_child_unsafe(
        const VariableAndHash<std::string>& name,
        DanglingBaseClassRef<SceneNode> node,
        const std::optional<VariableAndHash<std::string>>& global_name,
        ChildParentState child_parent_state);
    void clear_unsafe();
    ViewableRemoteObject remote_viewable_;
    DanglingBaseClassPtr<Scene> scene_;
    DanglingBaseClassPtr<SceneNode> parent_;
    DanglingBaseClassPtr<IAbsoluteMovable> absolute_movable_;
    DanglingBaseClassPtr<IRelativeMovable> relative_movable_;
    std::unique_ptr<INodeModifier> node_modifier_;
    std::unordered_map<DanglingBaseClassPtr<IRenderableScene>, std::unordered_set<DanglingBaseClassPtr<INodeHider>>> node_hiders_;
    DanglingBaseClassPtr<IAbsoluteObserver> absolute_observer_;
    DanglingBaseClassPtr<IAbsoluteObserver> sticky_absolute_observer_;
    std::unique_ptr<Camera> camera_;
    StringWithHashUnorderedMap<std::shared_ptr<RenderableWithStyle>> renderables_;
    std::shared_ptr<IParticleRenderer> particle_renderer_;
    StringWithHashUnorderedMap<SceneNodeChild> children_;
    StringWithHashUnorderedMap<SceneNodeChild> aggregate_children_;
    StringWithHashUnorderedMap<SceneNodeInstances> instances_children_;
    StringWithHashUnorderedMap<SceneNodeInstances> collide_only_instances_children_;
    StringWithHashUnorderedMap<VariableAndHash<std::string>> global_2_child_;
    std::list<std::shared_ptr<Light>> lights_;
    std::list<std::shared_ptr<Skidmark>> skidmarks_;
    OffsetAndQuaternion<float, ScenePos> trafo_;
    QuaternionSeries<float, ScenePos, NINTERPOLATED> trafo_history_;
    bool trafo_history_invalidated_;
    float scale_;
    FixedArray<float, 3, 3> rotation_matrix_;
    PoseInterpolationMode interpolation_mode_;
    SceneNodeDomain domain_;
    std::shared_ptr<AnimationState> animation_state_;
    std::list<std::shared_ptr<ColorStyle>> color_styles_;
    std::unique_ptr<AnimationStateUpdater> animation_state_updater_;
    SceneNodeBone bone_;
    VariableAndHash<std::string> periodic_animation_;
    VariableAndHash<std::string> aperiodic_animation_;
    SceneNodeState state_;
    mutable SafeAtomicRecursiveSharedMutex mutex_;
    mutable SafeAtomicRecursiveSharedMutex pose_mutex_;
    mutable SafeAtomicRecursiveSharedMutex parent_mutex_;
    ShutdownPhase shutdown_phase_;
    std::string debug_message_;
};

std::ostream& operator << (std::ostream& ostr, DanglingBaseClassPtr<const SceneNode> node);

}
