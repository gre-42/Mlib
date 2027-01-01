#include "Scene_Node.hpp"
#include <Mlib/Geometry/Cameras/Camera.hpp>
#include <Mlib/Geometry/Coordinates/Homogeneous.hpp>
#include <Mlib/Geometry/Material/Blending_Pass_Type.hpp>
#include <Mlib/Geometry/Material/Render_Pass.hpp>
#include <Mlib/Geometry/Physics_Material.hpp>
#include <Mlib/Geometry/Primitives/Axis_Aligned_Bounding_Box.hpp>
#include <Mlib/Geometry/Primitives/Bounding_Sphere.hpp>
#include <Mlib/Iterator/Un_Guarded_Iterator.hpp>
#include <Mlib/Math/Fixed_Math.hpp>
#include <Mlib/Math/Fixed_Rodrigues.hpp>
#include <Mlib/Math/Transformation/Bijection.hpp>
#include <Mlib/Math/Transformation/Quaternion.hpp>
#include <Mlib/Math/Transformation/Tait_Bryan_Angles.hpp>
#include <Mlib/Memory/Recursive_Deletion.hpp>
#include <Mlib/Os/Os.hpp>
#include <Mlib/Os/Threads/Throwing_Defer_Lock_Guard.hpp>
#include <Mlib/Os/Threads/Unlock_Guard.hpp>
#include <Mlib/Physics/Units.hpp>
#include <Mlib/Scene_Config/Interpolation_Thresholds.hpp>
#include <Mlib/Scene_Config/Scene_Graph_Config.hpp>
#include <Mlib/Scene_Graph/Animation/Animation_State_Updater.hpp>
#include <Mlib/Scene_Graph/Containers/List_Of_Blended.hpp>
#include <Mlib/Scene_Graph/Containers/Scene.hpp>
#include <Mlib/Scene_Graph/Elements/Animation_State.hpp>
#include <Mlib/Scene_Graph/Elements/Blended.hpp>
#include <Mlib/Scene_Graph/Elements/Color_Style.hpp>
#include <Mlib/Scene_Graph/Elements/Dynamic_Style.hpp>
#include <Mlib/Scene_Graph/Elements/Light.hpp>
#include <Mlib/Scene_Graph/Elements/Renderable.hpp>
#include <Mlib/Scene_Graph/Elements/Renderable_With_Style.hpp>
#include <Mlib/Scene_Graph/Elements/Rendering_Strategies.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Time.hpp>
#include <Mlib/Scene_Graph/Elements/Skidmark.hpp>
#include <Mlib/Scene_Graph/Interfaces/IDynamic_Lights.hpp>
#include <Mlib/Scene_Graph/Interfaces/IParticle_Renderer.hpp>
#include <Mlib/Scene_Graph/Interfaces/IRenderable_Scene.hpp>
#include <Mlib/Scene_Graph/Interfaces/Scene_Node/IAbsolute_Movable.hpp>
#include <Mlib/Scene_Graph/Interfaces/Scene_Node/IAbsolute_Observer.hpp>
#include <Mlib/Scene_Graph/Interfaces/Scene_Node/INode_Hider.hpp>
#include <Mlib/Scene_Graph/Interfaces/Scene_Node/INode_Modifier.hpp>
#include <Mlib/Scene_Graph/Interfaces/Scene_Node/IRelative_Movable.hpp>
#include <Mlib/Scene_Graph/Render_Pass.hpp>
#include <Mlib/Scene_Graph/Resources/Scene_Node_Resources.hpp>
#include <mutex>
#include <stdexcept>

using namespace Mlib;

static const auto NO_ANIMATION = VariableAndHash<std::string>{ "<no_animation>" };

SceneNode::SceneNode(
    const FixedArray<ScenePos, 3>& position,
    const FixedArray<float, 3>& rotation,
    float scale,
    std::optional<std::chrono::steady_clock::time_point> time,
    PoseInterpolationMode interpolation_mode,
    SceneNodeDomain domain,
    const ViewableRemoteObject& remote_viewable)
    : clearing_observers{ *this }
    , destruction_observers{ *this }
    , remote_viewable_{ remote_viewable }
    , scene_{ nullptr }
    , parent_{ nullptr }
    , absolute_movable_{ nullptr }
    , relative_movable_{ nullptr }
    , absolute_observer_{ nullptr }
    , sticky_absolute_observer_{ nullptr }
    , camera_{ nullptr }
    , renderables_{ "Renderables" }
    , children_{ "Children" }
    , aggregate_children_{ "Aggregate children" }
    , instances_children_{ "Instances children" }
    , collide_only_instances_children_{ "Collide-only instances children" }
    , global_2_child_{ "Global child" }
    , trafo_{ OffsetAndQuaternion<float, ScenePos>::from_tait_bryan_angles({ rotation, position }) }
    , trafo_history_{ trafo_, std::chrono::steady_clock::now() }
    , trafo_history_invalidated_{ false }
    , scale_{ scale }
    , rotation_matrix_{ tait_bryan_angles_2_matrix(rotation) }
    , interpolation_mode_{ interpolation_mode }
    , domain_{ domain }
    , state_{ SceneNodeState::DETACHED }
    , shutdown_phase_{ ShutdownPhase::NONE }
{
    switch (interpolation_mode) {
    case PoseInterpolationMode::UNDEFINED:
        throw std::runtime_error("Scene node pose interpolation mode is undefined");
    case PoseInterpolationMode::DISABLED:
        break;
    case PoseInterpolationMode::ENABLED:
    case PoseInterpolationMode::ENABLED_WO_CHECKS:
        if (time.has_value()) {
            trafo_history_.append(trafo_, *time);
        }
    }
}

SceneNode::SceneNode(
    PoseInterpolationMode interpolation_mode,
    SceneNodeDomain domain,
    const ViewableRemoteObject& remote_viewable)
    : SceneNode{
        fixed_zeros<ScenePos, 3>(),
        fixed_zeros<float, 3>(),
        1.f,
        std::nullopt,
        interpolation_mode,
        domain,
        remote_viewable}
{}

void SceneNode::shutdown() {
    if (state_ == SceneNodeState::STATIC) {
        if (scene_ == nullptr) {
            verbose_abort("ERROR: Scene is null in static node");
        }
        if (parent_ == nullptr) {
            if (!scene_->shutting_down()) {
                verbose_abort("ERROR: Static root node is being deleted but scene not shutting down");
            }
        } else if (parent_->shutdown_phase() == ShutdownPhase::NONE) {
            verbose_abort("ERROR: Static child node is being deleted but parent not shutting down");
        }
    }
    if (shutdown_phase_ != ShutdownPhase::NONE) {
        verbose_abort("SceneNode::shutdown already called");
    }
    shutdown_phase_ = ShutdownPhase::IN_PROGRESS;
    on_destroy.early.clear();
    clear_unsafe();
    parent_ = nullptr;
    destruction_observers.clear();
    destruction_pointers.clear();
    on_destroy.deflt.clear();
    on_destroy.late.clear();
    if (!on_destroy.empty()) {
        verbose_abort("SceneNode::shutdown: on_destroy not empty");;
    }
    if (sticky_absolute_observer_ != nullptr) {
        verbose_abort("Sticky absolute observer not null");
    }
    shutdown_phase_ = ShutdownPhase::FINISHED;
}

SceneNode::~SceneNode() {
    if (shutdown_phase_ != ShutdownPhase::FINISHED) {
        verbose_abort("SceneNode::shutdown not called before dtor");
    }
}

ShutdownPhase SceneNode::shutdown_phase() const {
    // The destruction order is specified explicitly
    // in the "shutdown()" method.
    return shutdown_phase_;
}

void SceneNode::set_parent(DanglingBaseClassRef<SceneNode> parent) {
    std::scoped_lock lock{ parent_mutex_ };
    if (has_parent()) {
        throw std::runtime_error("Node already has a parent");
    }
    parent_ = parent.ptr().set_loc(CURRENT_SOURCE_LOCATION);
}

bool SceneNode::has_parent() const {
    std::shared_lock lock{ parent_mutex_ };
    return (parent_ != nullptr);
}

DanglingBaseClassRef<SceneNode> SceneNode::parent() {
    std::shared_lock lock{ parent_mutex_ };
    if (!has_parent()) {
        throw std::runtime_error("Node has no parent");
    }
    return *parent_;
}

DanglingBaseClassRef<const SceneNode> SceneNode::parent() const {
    return const_cast<SceneNode*>(this)->parent();
}

void SceneNode::setup_child_unsafe(
    const VariableAndHash<std::string>& name,
    DanglingBaseClassRef<SceneNode> node,
    const std::optional<VariableAndHash<std::string>>& global_name,
    ChildParentState child_parent_state)
{
    // Required in SceneNonde::~SceneNode
    if (global_name.has_value() && (scene_ == nullptr)) {
        throw std::runtime_error("Parent of registered node " + *name + " does not have a scene");
    }
    if (name->empty()) {
        throw std::runtime_error("Child node has no name");
    }
    if (child_parent_state == ChildParentState::PARENT_NOT_SET) {
        if (node->parent_ != nullptr) {
            throw std::runtime_error("Scene node \"" + *name + "\" already has a parent");
        }
        node->parent_ = {*this, CURRENT_SOURCE_LOCATION};
    } else if (node->parent_ != DanglingBaseClassPtr<SceneNode>{*this, CURRENT_SOURCE_LOCATION}) {
        throw std::runtime_error("Child parent mismatch");
    }
    if ((scene_ != nullptr) != (state_ != SceneNodeState::DETACHED)) {
        throw std::runtime_error("Conflicting scene nullness and node state");
    }
    if (scene_ != nullptr) {
        node->set_scene_and_state_unsafe(*scene_, state_);
    }
    if (global_name.has_value()) {
        global_2_child_.add(*global_name, name);
    }
}

DanglingBaseClassRef<INodeModifier> SceneNode::get_node_modifier(SourceLocation loc) const {
    std::shared_lock lock{ mutex_ };
    if (node_modifier_ == nullptr) {
        throw std::runtime_error("Node modifier not set");
    }
    return {*node_modifier_, loc};
}

void SceneNode::set_node_modifier(std::unique_ptr<INodeModifier>&& node_modifier)
{
    std::scoped_lock lock{ mutex_ };
    if (node_modifier_ != nullptr) {
        throw std::runtime_error("Node modifier already set");
    }
    node_modifier_ = std::move(node_modifier);
}

bool SceneNode::contains_node_hider(
    const DanglingBaseClassPtr<IRenderableScene>& renderable_scene,
    const DanglingBaseClassRef<INodeHider>& node_hider) const
{
    std::shared_lock lock{ mutex_ };
    auto avail = node_hiders_.find(renderable_scene);
    if (avail == node_hiders_.end()) {
        return false;
    }
    return avail->second.contains(node_hider.ptr());
}

void SceneNode::insert_node_hider(
    const DanglingBaseClassPtr<IRenderableScene>& renderable_scene,
    const DanglingBaseClassRef<INodeHider>& node_hider)
{
    std::scoped_lock lock{ mutex_ };
    auto it = node_hiders_[renderable_scene].insert(node_hider.ptr());
    if (!it.second) {
        lerr() << "old: " << it.first->loc();
        lerr() << "new: " << node_hider.loc();
        throw std::runtime_error("Node hider already inserted");
    }
}

void SceneNode::remove_node_hider(
    const DanglingBaseClassPtr<IRenderableScene>& renderable_scene,
    const DanglingBaseClassRef<INodeHider>& node_hider)
{
    std::scoped_lock lock{ mutex_ };
    auto avail = node_hiders_.find(renderable_scene);
    if (avail == node_hiders_.end()) {
        verbose_abort("Could not find node hider to be deleted (0)");
    }
    if (avail->second.erase(node_hider.ptr()) != 1) {
        verbose_abort("Could not remove node hider");
    }
    if (avail->second.empty()) {
        node_hiders_.erase(avail);
    }
}

void SceneNode::set_absolute_movable(
    DanglingBaseClassRef<IAbsoluteMovable> absolute_movable)
{
    if (!absolute_movable->is_deactivated(0)) {
        auto mp = absolute_movable->get_new_absolute_model_matrix().affine();
        auto np = absolute_model_matrix().affine();
        if (max(abs(mp - np)) > 1e-6) {
            throw std::runtime_error((std::stringstream() <<
                "Absolute movable pose differs from node. Absolute movable:\n" << mp <<
                ". Node:\n" << np).str());
        }
    }
    std::scoped_lock lock{ mutex_ };
    if (absolute_movable_ != nullptr) {
        verbose_abort("Absolute movable already set");
    }
    absolute_movable_ = absolute_movable.ptr();
}

DanglingBaseClassRef<IAbsoluteMovable> SceneNode::get_absolute_movable(SourceLocation loc) const {
    std::shared_lock lock{ mutex_ };
    if (absolute_movable_ == nullptr) {
        throw std::runtime_error("Absolute movable not set");
    }
    return *absolute_movable_.set_loc(loc);
}

bool SceneNode::has_absolute_movable() const {
    std::shared_lock lock{ mutex_ };
    return (absolute_movable_ != nullptr);
}

void SceneNode::clear_absolute_movable() {
    std::scoped_lock lock{ mutex_ };
    absolute_movable_ = nullptr;
}

DanglingBaseClassRef<IRelativeMovable> SceneNode::get_relative_movable(SourceLocation loc) const {
    std::shared_lock lock{ mutex_ };
    if (relative_movable_ == nullptr) {
        throw std::runtime_error("Relative movable not set");
    }
    return *relative_movable_.set_loc(loc);
}

bool SceneNode::has_relative_movable() const {
    std::shared_lock lock{ mutex_ };
    return (relative_movable_ != nullptr);
}

void SceneNode::clear_relative_movable() {
    std::scoped_lock lock{ mutex_ };
    relative_movable_ = nullptr;
}

void SceneNode::set_relative_movable(const observer_ptr<IRelativeMovable, SceneNode&>& relative_movable)
{
    auto mr = relative_model_matrix();
    auto ma = absolute_model_matrix();
    std::scoped_lock lock{ mutex_ };
    if (relative_movable_ != nullptr) {
        throw std::runtime_error("Relative movable already set");
    }
    relative_movable_ = relative_movable.get();
    relative_movable_->set_initial_relative_model_matrix(mr);
    relative_movable_->set_absolute_model_matrix(ma);
    if (relative_movable.observer() != nullptr) {
        clearing_observers.add(*relative_movable.observer());
    }
}

bool SceneNode::has_absolute_observer() const {
    std::shared_lock lock{ mutex_ };
    return absolute_observer_ != nullptr;
}

DanglingBaseClassRef<IAbsoluteObserver> SceneNode::get_absolute_observer() const {
    std::shared_lock lock{ mutex_ };
    if (absolute_observer_ == nullptr) {
        throw std::runtime_error("Absolute observer not set");
    }
    return *absolute_observer_;
}

bool SceneNode::has_sticky_absolute_observer() const {
    std::shared_lock lock{ mutex_ };
    return sticky_absolute_observer_ != nullptr;
}

DanglingBaseClassRef<IAbsoluteObserver> SceneNode::get_sticky_absolute_observer() const {
    std::shared_lock lock{ mutex_ };
    if (sticky_absolute_observer_ == nullptr) {
        throw std::runtime_error("Sticky absolute observer not set");
    }
    return *sticky_absolute_observer_;
}

void SceneNode::set_absolute_observer(const DanglingBaseClassRef<IAbsoluteObserver>& absolute_observer)
{
    auto m = absolute_model_matrix();
    std::scoped_lock lock{ mutex_ };
    if (absolute_observer_ != nullptr) {
        throw std::runtime_error("Absolute observer already set");
    }
    absolute_observer_ = absolute_observer.ptr();
    absolute_observer_->set_absolute_model_matrix(m);
}

void SceneNode::set_sticky_absolute_observer(const DanglingBaseClassRef<IAbsoluteObserver>& sticky_absolute_observer)
{
    auto m = absolute_model_matrix();
    std::scoped_lock lock{ mutex_ };
    if (sticky_absolute_observer_ != nullptr) {
        throw std::runtime_error("Sticky absolute observer already set");
    }
    sticky_absolute_observer_ = sticky_absolute_observer.ptr();
    sticky_absolute_observer_->set_absolute_model_matrix(m);
}

void SceneNode::add_renderable(
    const VariableAndHash<std::string>& name,
    const std::shared_ptr<const Renderable>& renderable)
{
    std::scoped_lock lock{ mutex_ };
    if (name->empty()) {
        throw std::runtime_error("Renderable has no name");
    }
    if (!renderables_.try_emplace(name, std::make_shared<RenderableWithStyle>(renderable)).second) {
        throw std::runtime_error("Renderable with name " + *name + " already exists");
    }
}

void SceneNode::set_particle_renderer(
    const VariableAndHash<std::string>& name,
    std::shared_ptr<IParticleRenderer> particle_renderer)
{
    std::scoped_lock lock{ mutex_ };
    if (particle_renderer_ != nullptr) {
        throw std::runtime_error("Particle renderer already set");
    }
    particle_renderer_ = particle_renderer;
    add_renderable(name, particle_renderer);
}

std::shared_ptr<IParticleRenderer> SceneNode::get_particle_renderer() const {
    std::shared_lock lock{ mutex_ };
    if (particle_renderer_ == nullptr) {
        throw std::runtime_error("Particle renderer not set");
    }
    return particle_renderer_;
}

bool SceneNode::has_node_modifier() const {
    ThrowingDeferLockGuard<SafeAtomicRecursiveSharedMutex> scene_lock;
    if (scene_ != nullptr) {
        scene_lock.lock(scene_->delete_node_mutex);
    }
    std::shared_lock lock{ mutex_ };
    return node_modifier_ != nullptr;
}

void SceneNode::clear_renderable_instance(const VariableAndHash<std::string>& name) {
    std::scoped_lock lock{ mutex_ };
    auto it = renderables_.find(name);
    if (it == renderables_.end()) {
        verbose_abort("Could not clear renderable with name \"" + *name + '"');
    }
    assert_true(it->second != nullptr);
    if (it->second->get() == particle_renderer_.get()) {
        particle_renderer_ = nullptr;
    }
    renderables_.erase(it);
}

void SceneNode::clear_absolute_observer() {
    std::scoped_lock lock{ mutex_ };
    if (absolute_observer_ == nullptr) {
        verbose_abort("Absolute observer not set");
    }
    absolute_observer_ = nullptr;
}

void SceneNode::clear_sticky_absolute_observer() {
    std::scoped_lock lock{ mutex_ };
    if (sticky_absolute_observer_ == nullptr) {
        verbose_abort("Sticky absolute observer not set");
    }
    sticky_absolute_observer_ = nullptr;
}

void SceneNode::clear() {
    ThrowingDeferLockGuard<SafeAtomicRecursiveSharedMutex> scene_lock;
    if (scene_ != nullptr) {
        scene_lock.lock(scene_->delete_node_mutex);
    }
    if (shutdown_phase() == ShutdownPhase::FINISHED) {
        verbose_abort("Node to be cleared is shutting down");
    }
    clear_unsafe();
}

void SceneNode::clear_unsafe() {
    ThrowingDeferLockGuard<SafeAtomicRecursiveSharedMutex> scene_lock;
    if (scene_ != nullptr) {
        if (any(domain_ & SceneNodeDomain::PHYSICS)) {
            scene_lock.lock(scene_->delete_node_mutex);
        } else if (domain_ == SceneNodeDomain::RENDER) {
            scene_lock.lock(scene_->render_mutex);
        } else {
            verbose_abort("Unsupported scene node domain: \"" + std::to_string((int)domain_));
        }
    }
    clearing_observers.clear();
    clearing_pointers.clear();
    on_clear.early.clear();

    {
        std::scoped_lock lock{ mutex_ };

        absolute_movable_ = nullptr;
        relative_movable_ = nullptr;
        node_modifier_ = nullptr;
        node_hiders_.clear();
        absolute_observer_ = nullptr;
        if (camera_ != nullptr) {
            if (scene_ == nullptr) {
                camera_ = nullptr;
            } else {
                scene_->add_to_trash_can(std::move(camera_));
            }
        }
        renderables_.clear();
        auto add_child_to_trash = [this](const auto& child){
            if (child.mapped().scene_node->shutdown_phase() == ShutdownPhase::IN_PROGRESS) {
                verbose_abort("Child node \"" + *child.key() + "\" already shutting down");
            }
            if (child.mapped().scene_node->shutdown_phase() == ShutdownPhase::FINISHED) {
                return;
            }
            child.mapped().scene_node->shutdown();
            if (scene_ != nullptr) {
                if (child.mapped().global_name.has_value()) {
                    scene_->unregister_node(*child.mapped().global_name);
                    if (global_2_child_.erase(*child.mapped().global_name) != 1) {
                        verbose_abort("Could not remove global child (0) \"" + **child.mapped().global_name + '"');
                    }
                }
                // linfo() << "c add " << child.mapped().scene_node.get(CURRENT_SOURCE_LOCATION).get() << " " << child.key();
                scene_->add_to_trash_can(std::move(child.mapped().scene_node));
            }
            };
        clear_map_recursively(children_, add_child_to_trash);
        clear_map_recursively(aggregate_children_, add_child_to_trash);
        clear_map_recursively(instances_children_, add_child_to_trash);
        clear_map_recursively(collide_only_instances_children_, add_child_to_trash);
        lights_.clear();
        skidmarks_.clear();
        animation_state_ = nullptr;
        color_styles_.clear();
        animation_state_updater_ = nullptr;
        periodic_animation_ = VariableAndHash<std::string>{};
        aperiodic_animation_ = VariableAndHash<std::string>{};
    }
    on_clear.late.clear();
}

void SceneNode::add_child(
    const VariableAndHash<std::string>& name,
    std::unique_ptr<SceneNode>&& node,
    const std::optional<VariableAndHash<std::string>>& global_name,
    ChildParentState child_parent_state)
{
    auto nref = DanglingBaseClassRef<SceneNode>{*node, CURRENT_SOURCE_LOCATION};
    std::scoped_lock lock{ mutex_ };
    if (!children_.try_emplace(
        name,
        global_name,
        std::move(node)).second)
    {
        throw std::runtime_error("Child node with name " + *name + " already exists");
    }
    setup_child_unsafe(name, nref, global_name, child_parent_state);
}

DanglingBaseClassRef<SceneNode> SceneNode::get_child(const VariableAndHash<std::string>& name) {
    std::shared_lock lock{ mutex_ };
    auto it = children_.try_get(name);
    if (it == nullptr) {
        throw std::runtime_error("Node does not have a child with name \"" + *name + '"');
    }
    return {*it->scene_node, CURRENT_SOURCE_LOCATION};
}

DanglingBaseClassRef<const SceneNode> SceneNode::get_child(const VariableAndHash<std::string>& name) const {
    return const_cast<SceneNode*>(this)->get_child(name);
}

void SceneNode::remove_local_child(const VariableAndHash<std::string>& name) {
    std::scoped_lock lock{ mutex_ };
    if (state_ == SceneNodeState::STATIC) {
        verbose_abort("Cannot shutdown child \"" + *name + "\" from static node");
    }
    auto* it = children_.try_get(name);
    if (it == nullptr) {
        verbose_abort("Cannot shutdown child with name \"" + *name + "\" because it does not exist");
    }
    if (it->scene_node->shutdown_phase() != ShutdownPhase::NONE) {
        verbose_abort("Child node \"" + *name + "\" shutting down (2)");
    }
    it->scene_node->shutdown();
    if (it->global_name.has_value()) {
        if (scene_ == nullptr) {
            verbose_abort("Can not deregister child \"" + *name + "\" because scene is not set");
        }
        scene_->unregister_node(*it->global_name);
        if (global_2_child_.erase(*it->global_name) != 1) {
            verbose_abort("Could not remove global child (1) \"" + **it->global_name + '"');
        }
    }
}

void SceneNode::remove_global_child(const VariableAndHash<std::string>& name) {
    auto local = global_2_child_.get(name);
    remove_local_child(local);
}

bool SceneNode::contains_child(const VariableAndHash<std::string>& name) const {
    std::shared_lock lock{ mutex_ };
    return children_.contains(name);
}

void SceneNode::add_aggregate_child(
    const VariableAndHash<std::string>& name,
    std::unique_ptr<SceneNode>&& node,
    const std::optional<VariableAndHash<std::string>>& global_name,
    ChildParentState child_parent_state)
{
    auto nref = DanglingBaseClassRef<SceneNode>{*node, CURRENT_SOURCE_LOCATION};
    std::scoped_lock lock{ mutex_ };
    if (!aggregate_children_.try_emplace(name, SceneNodeChild{
        .global_name = global_name,
        .scene_node = std::move(node)}).second)
    {
        throw std::runtime_error("Aggregate node with name " + *name + " already exists");
    }
    setup_child_unsafe(name, nref, global_name, child_parent_state);
}

void SceneNode::add_instances_child(
    const VariableAndHash<std::string>& name,
    std::unique_ptr<SceneNode>&& node,
    const std::optional<VariableAndHash<std::string>>& global_name,
    ChildParentState child_parent_state)
{
    std::scoped_lock lock{ mutex_ };
    if (collide_only_instances_children_.contains(name) ||
        instances_children_.contains(name))
    {
        throw std::runtime_error("Instances node with name " + *name + " already exists");
    }
    auto emplace_instances_child = [&](StringWithHashUnorderedMap<SceneNodeInstances>& ic)
    {
        if (!ic.try_emplace(
            name,
            global_name,
            std::move(node),
            (CompressedScenePos)0.f,                                                                                // max_center_distance
            SceneNodeInstances::SmallInstances(fixed_full<CompressedScenePos, 3>(CompressedScenePos(15.f)), 12),    // small_instances
            std::list<PositionAndYAngleAndBillboardId<CompressedScenePos>>()).second)                               // large_instances 
        {
            verbose_abort("Internal error: Instances node with name " + *name + " already exists");
        }
    };
    auto nref = DanglingBaseClassRef<SceneNode>{*node, CURRENT_SOURCE_LOCATION};
    auto pm = node->physics_attributes();
    if (any(pm & PhysicsMaterial::ATTR_COLLIDE)
        #ifndef WITHOUT_GRAPHICS
        && !any(pm & PhysicsMaterial::ATTR_VISIBLE)
        #endif
    )
    {
        emplace_instances_child(collide_only_instances_children_);
    } else {
        if (!any(pm & PhysicsMaterial::ATTR_VISIBLE)) {
            throw std::runtime_error(
                "Node \"" + *name +
                "\" is neither collidable nor visible. Physics material: \"" +
                physics_material_to_string(pm) + '"');
        }
        emplace_instances_child(instances_children_);
    }
    setup_child_unsafe(name, nref, global_name, child_parent_state);
}

void SceneNode::add_instances_position(
    const VariableAndHash<std::string>& name,
    const FixedArray<CompressedScenePos, 3>& position,
    float yangle,
    BillboardId billboard_id)
{
    std::scoped_lock lock{ mutex_ };
    {
        auto cit = collide_only_instances_children_.try_get(name);
        if (cit != nullptr) {
            if (billboard_id != BILLBOARD_ID_NONE) {
                throw std::runtime_error("Billboard ID set in collide-only node \"" + *name + '"');
            }
            cit->large_instances.push_back(
                PositionAndYAngleAndBillboardId{
                    .position = position,
                    .billboard_id = billboard_id,
                    .yangle = yangle});
            return;
        }
    }
    auto cit = instances_children_.try_get(name);
    if (cit == nullptr) {
        throw std::runtime_error("Could not find instance node with name \"" + *name + '"');
    }
    ScenePos mcd2 = cit->scene_node->max_center_distance2(billboard_id);
    if (mcd2 == 0.) {
        throw std::runtime_error("Could not determine max_center_distance of node with name \"" + *name + '"');
    }
    if (mcd2 == INFINITY) {
        cit->large_instances.push_back(
            PositionAndYAngleAndBillboardId{
                .position = position,
                .billboard_id = billboard_id,
                .yangle = yangle}
        );
    } else {
        if (!std::isfinite(mcd2)) {
            throw std::runtime_error("max_center_distance is not finite");
        }
        cit->max_center_distance = std::max(cit->max_center_distance, (CompressedScenePos)std::sqrt(mcd2));
        if (yangle == 0.f) {
            cit->small_instances.insert(
                PositionAndBillboardId{
                    .position = position,
                    .billboard_id = billboard_id});
        } else {
            cit->small_instances.insert(
                PositionAndYAngleAndBillboardId{
                    .position = position,
                    .billboard_id = billboard_id,
                    .yangle = yangle});
        }
    }
}

void SceneNode::optimize_instances_search_time(std::ostream& ostr) const {
    std::shared_lock lock{ mutex_ };
    for (const auto& [name, i] : instances_children_) {
        ostr << *name << std::endl;
        i.small_instances.optimize_search_time(BvhDataRadiusType::ZERO, ostr);
        // i.small_instances.plot_svg<ScenePos>("/tmp/" + name + ".svg", 0, 1);
    }
}

bool SceneNode::has_camera() const {
    std::shared_lock lock{ mutex_ };
    return camera_ != nullptr;
}

void SceneNode::set_camera(std::unique_ptr<Camera>&& camera) {
    std::scoped_lock lock{ mutex_ };
    if (camera_ != nullptr) {
        throw std::runtime_error("Camera already set");
    }
    camera_ = std::move(camera);
}

DanglingBaseClassRef<Camera> SceneNode::get_camera(SourceLocation loc) const {
    std::shared_lock lock{ mutex_ };
    if (camera_ == nullptr) {
        throw std::runtime_error("Node has no camera");
    }
    return { *camera_, loc };
}

DanglingBaseClassPtr<Camera> SceneNode::try_get_camera(SourceLocation loc) const {
    std::shared_lock lock{ mutex_ };
    return { camera_.get(), loc };
}

void SceneNode::add_light(std::shared_ptr<Light> light) {
    std::scoped_lock lock{ mutex_ };
    lights_.emplace_back(std::move(light));
}

void SceneNode::add_skidmark(std::shared_ptr<Skidmark> skidmark) {
    std::scoped_lock lock{ mutex_ };
    skidmarks_.emplace_back(std::move(skidmark));
}

bool SceneNode::has_color_style(const VariableAndHash<std::string>& name) const {
    ThrowingDeferLockGuard<SafeAtomicRecursiveSharedMutex> scene_lock;
    if (scene_ != nullptr) {
        scene_lock.lock(scene_->delete_node_mutex);
    }
    std::shared_lock lock{ mutex_ };
    bool style_found = false;
    for (const auto& s : color_styles_) {
        if (!s->matches(name)) {
            continue;
        }
        if (style_found) {
            throw std::runtime_error("Node has multiple color styles matching \"" + *name + '"');
        }
        style_found = true;
    }
    return style_found;
}

ColorStyle& SceneNode::color_style(const VariableAndHash<std::string>& name) {
    return const_cast<ColorStyle&>(static_cast<const SceneNode*>(this)->color_style(name));
}

const ColorStyle& SceneNode::color_style(const VariableAndHash<std::string>& name) const {
    std::shared_lock lock{ mutex_ };
    const ColorStyle* result = nullptr;
    for (const auto& s : color_styles_) {
        if (!s->matches(name)) {
            continue;
        }
        if (result != nullptr) {
            throw std::runtime_error("Node has multiple color styles matching \"" + *name + '"');
        }
        result = s.get();
    }
    if (result == nullptr) {
        throw std::runtime_error("Node has no style matching \"" + *name + '"');
    }
    return *result;
}

void SceneNode::add_color_style(std::unique_ptr<ColorStyle>&& color_style) {
    ThrowingDeferLockGuard<SafeAtomicRecursiveSharedMutex> scene_lock;
    if (scene_ != nullptr) {
        scene_lock.lock(scene_->delete_node_mutex);
    }
    std::scoped_lock lock{ mutex_ };
    if ((state_ != SceneNodeState::DETACHED) && !renderables_.empty()) {
        throw std::runtime_error(
            "Color style was set after renderables on a non-detached node. "
            "This leads to a race condition.");
    }
    color_style->compute_hash();
    color_styles_.push_back(std::move(color_style));
}

void SceneNode::set_animation_state(
    std::unique_ptr<AnimationState>&& animation_state,
    AnimationStateAlreadyExistsBehavior already_exists_behavior)
{
    ThrowingDeferLockGuard<SafeAtomicRecursiveSharedMutex> scene_lock;
    if (scene_ != nullptr) {
        scene_lock.lock(scene_->delete_node_mutex);
    }
    std::scoped_lock lock{ mutex_ };
    // if (!renderables_.empty()) {
    //     throw std::runtime_error("Animation state was set after renderables, this leads to a race condition");
    // }
    if ((already_exists_behavior == AnimationStateAlreadyExistsBehavior::THROW) &&
        (animation_state_ != nullptr))
    {
        throw std::runtime_error("Animation state already set");
    }
    animation_state_ = std::move(animation_state);
}

void SceneNode::set_animation_state_updater(std::unique_ptr<AnimationStateUpdater>&& animation_state_updater) {
    ThrowingDeferLockGuard<SafeAtomicRecursiveSharedMutex> scene_lock;
    if (scene_ != nullptr) {
        scene_lock.lock(scene_->delete_node_mutex);
    }
    std::scoped_lock lock{ mutex_ };
    // if (!renderables_.empty()) {
    //     throw std::runtime_error("Animation state updater was set after renderables, this leads to a race condition");
    // }
    if (animation_state_updater_ != nullptr) {
        throw std::runtime_error("Scene node already has an animation state updater");
    }
    animation_state_updater_ = std::move(animation_state_updater);
}

bool SceneNode::is_deactivated(uint32_t rec) const {
    if (rec > 100) {
        throw std::runtime_error("SceneNode::is_deactivated recursion depth exceeded");
    }
    if ((absolute_movable_ != nullptr) && absolute_movable_->is_deactivated(rec + 1)) {
        return true;
    }
    return false;
}

void SceneNode::move(
    const TransformationMatrix<float, ScenePos, 3>& v,
    float dt,
    const SceneTime& time,
    SceneNodeResources* scene_node_resources,
    const AnimationState* animation_state)
{
    ThrowingDeferLockGuard<SafeAtomicRecursiveSharedMutex> scene_lock;
    if (scene_ != nullptr) {
        scene_lock.lock(scene_->delete_node_mutex);
    }
    {
        std::unique_lock lock{ mutex_ };
        if (state_ == SceneNodeState::STATIC) {
            throw std::runtime_error("Cannot move static node");
        }
        if (is_deactivated(0)) {
            return;
        }
        if (node_modifier_ != nullptr) {
            node_modifier_->modify_node();
        }
        if (animation_state_ != nullptr) {
            if (animation_state_->aperiodic_animation_frame.active()) {
                animation_state_->aperiodic_animation_frame.advance_time(dt);
            } else {
                animation_state_->periodic_skelletal_animation_frame.advance_time(dt);
            }
            if (animation_state_updater_ != nullptr) {
                auto s = animation_state_updater_->update_animation_state(*animation_state_);
                if (s != nullptr) {
                    set_animation_state(std::move(s), AnimationStateAlreadyExistsBehavior::REPLACE);
                }
            }
        }
        const AnimationState* estate = animation_state_ != nullptr
            ? animation_state_.get()
            : animation_state;
        if (!bone_.name->empty()) {
            if (estate == nullptr) {
                throw std::runtime_error("Bone name is not empty, but animation state is not set");
            }
            auto apply_scene_node_animation = [&](float time, const VariableAndHash<std::string>& animation_name){
                if (animation_name->empty() || animation_name == NO_ANIMATION) {
                    return;
                }
                if (scene_node_resources == nullptr) {
                    throw std::runtime_error("Scene node animation without scene node resources");
                }
                if (std::isnan(time)) {
                    throw std::runtime_error("Scene node animation loop time is NAN");
                }
                StringWithHashUnorderedMap<uint32_t> bone_indices{"Bone index"};
                bone_indices.add(bone_.name, 0);
                auto poses = scene_node_resources->get_absolute_poses(
                    animation_name,
                    time,
                    bone_indices);
                if (poses.size() != 1) {
                    throw std::runtime_error("Error calculating bone with name \"node\" in animation \"" + *animation_name + '"');
                }
                const auto& pose = poses.front();
                OffsetAndQuaternion<float, ScenePos> q1{pose.t.casted<ScenePos>(), pose.q};
                auto res_pose = trafo_.slerp(q1, 1.f - bone_.smoothness);
                res_pose.q = res_pose.q.slerp(Quaternion<float>::identity(), 1.f - bone_.rotation_strength);
                set_relative_pose(
                    res_pose.t,
                    res_pose.q.to_tait_bryan_angles(),
                    scale(),
                    SceneTime::successor());
            };
            if (estate->aperiodic_animation_frame.active()) {
                apply_scene_node_animation(
                    estate->aperiodic_animation_frame.time(),
                    aperiodic_animation_->empty()
                        ? estate->aperiodic_skelletal_animation_name
                        : aperiodic_animation_);
            } else {
                apply_scene_node_animation(
                    estate->periodic_skelletal_animation_frame.time(),
                    periodic_animation_->empty()
                        ? estate->periodic_skelletal_animation_name
                        : periodic_animation_);
            }
        }
        TransformationMatrix<float, ScenePos, 3> v2 = uninitialized;
        if ((absolute_movable_ != nullptr) && (relative_movable_ != nullptr)) {
            auto ma = absolute_movable_->get_new_absolute_model_matrix();
            auto mr = v * ma;
            relative_movable_->set_updated_relative_model_matrix(mr);
            relative_movable_->set_absolute_model_matrix(ma);
            auto mr2 = relative_movable_->get_new_relative_model_matrix();
            set_relative_pose(mr2.t, matrix_2_tait_bryan_angles(mr2.R), 1.f, SceneTime::successor());
            v2 = relative_view_matrix() * v;
            absolute_movable_->set_absolute_model_matrix(v2.inverted_scaled(), CURRENT_SOURCE_LOCATION);
        } else {
            if (absolute_movable_ != nullptr) {
                auto m = absolute_movable_->get_new_absolute_model_matrix();
                m = v * m;
                set_relative_pose(m.t, matrix_2_tait_bryan_angles(m.R), 1, SceneTime::successor());
            }
            v2 = relative_view_matrix() * v;
            if (relative_movable_ != nullptr) {
                relative_movable_->set_absolute_model_matrix(v2.inverted_scaled());
                auto m = relative_movable_->get_new_relative_model_matrix();
                set_relative_pose(m.t, matrix_2_tait_bryan_angles(m.R), 1, SceneTime::successor());
                v2 = relative_view_matrix() * v;
            }
        }
        if (absolute_observer_ != nullptr) {
            absolute_observer_->set_absolute_model_matrix(v2.inverted_scaled());
        }
        if (sticky_absolute_observer_ != nullptr) {
            sticky_absolute_observer_->set_absolute_model_matrix(v2.inverted_scaled());
        }
        for (const auto& [child_name, child] : children_) {
            OptionalUnlockGuard ulock{ lock, state_ == SceneNodeState::STATIC };
            try {
                child.scene_node->move(v2, dt, time, scene_node_resources, estate);
            } catch (const std::runtime_error& e) {
                throw std::runtime_error("Error moving node \"" + *child_name + "\": " + e.what());
            }
            if ((child.scene_node->shutdown_phase() == ShutdownPhase::NONE) && child.scene_node->to_be_deleted(time)) {
                remove_local_child(child_name);
            }
        }
        children_.erase_if([this](auto& child){
            if (child.second.scene_node->shutdown_phase() != ShutdownPhase::NONE) {
                if (scene_ != nullptr) {
                    scene_->add_to_trash_can(std::move(child.second.scene_node));
                }
                return true;
            }
            return false;
        });
    }
    std::scoped_lock lock{ pose_mutex_ };
    if (any(time.type() & SceneTimeType::INITIAL) ||
        trafo_history_invalidated_ ||
        (interpolation_mode_ == PoseInterpolationMode::DISABLED))
    {
        trafo_history_.clear();
        trafo_history_invalidated_ = false;
    }
    if (!trafo_history_.empty() &&
        (interpolation_mode_ != PoseInterpolationMode::ENABLED_WO_CHECKS))
    {
        const auto& newest = trafo_history_.newest();
        auto distance = max(abs(newest.t - trafo_.t));
        if (distance > INTERPOLATION_ERROR_DISTANCE) {
            std::stringstream sstr;
            sstr << "Detected large interpolation distance: " << distance << " old = " << newest.t << " new = " << trafo_.t;
            throw std::runtime_error(sstr.str());
        }
    }
    if (any(time.type() & SceneTimeType::WITH_TIME)) {
        trafo_history_.append(trafo_, time.time());
    }
}

bool SceneNode::to_be_deleted(const SceneTime& time) const {
    std::shared_lock lock{ mutex_ };
    if ((animation_state_ == nullptr) ||
        !animation_state_->delete_node_when_aperiodic_animation_finished)
    {
        return false;
    }
    if (!any(time.type() & SceneTimeType::WITH_TIME)) {
        throw std::runtime_error("Animated nodes require time");
    }
    return
        animation_state_->aperiodic_animation_frame.ran_to_completion() ||
        std::visit(
            [&time]<class RefTime>(const RefTime& reference_time) -> bool
            {
                if constexpr (std::is_same_v<RefTime, AperiodicReferenceTime>) {
                    return reference_time.ran_to_completion(time.time());
                }
                return false;
            },
            animation_state_->reference_time);
}

void SceneNode::set_bone(const SceneNodeBone& bone) {
    std::scoped_lock lock{ mutex_ };
    bone_ = bone;
}

void SceneNode::set_periodic_animation(const VariableAndHash<std::string>& name) {
    std::scoped_lock lock{ mutex_ };
    periodic_animation_ = name;
}

void SceneNode::set_aperiodic_animation(const VariableAndHash<std::string>& name) {
    std::scoped_lock lock{ mutex_ };
    aperiodic_animation_ = name;
}

bool SceneNode::visit_all(
    const TransformationMatrix<float, ScenePos, 3>& parent_m,
    const std::function<bool(
        const TransformationMatrix<float, ScenePos, 3>& m,
        const StringWithHashUnorderedMap<std::shared_ptr<RenderableWithStyle>>& renderables)>& func) const
{
    auto m = parent_m * relative_model_matrix();
    std::shared_lock lock{ mutex_ };
    if (!func(m, renderables_)) {
        return false;
    }
    for (const auto& [_, n] : children_) {
        if (!n.scene_node->visit_all(m, func)) {
            return false;
        }
    }
    return true;
}

PhysicsMaterial SceneNode::physics_attributes() const {
    PhysicsMaterial result = PhysicsMaterial::NONE;
    std::shared_lock lock{ mutex_ };
    for (const auto& [_, r] : renderables_) {
        result |= (*r)->physics_attributes();
    }
    for (const auto& [_, n] : children_) {
        result |= n.scene_node->physics_attributes();
    }
    for (const auto& [_, n] : aggregate_children_) {
        result |= n.scene_node->physics_attributes();
    }
    for (const auto& [_, n] : instances_children_) {
        result |= n.scene_node->physics_attributes();
    }
    for (const auto& [_, n] : collide_only_instances_children_) {
        result |= n.scene_node->physics_attributes();
    }
    return result;
}

RenderingStrategies SceneNode::rendering_strategies() const {
    RenderingStrategies result = RenderingStrategies::NONE;
    std::shared_lock lock{ mutex_ };
    for (const auto& [_, r] : renderables_) {
        result |= (*r)->rendering_strategies();
    }
    for (const auto& [_, n] : children_) {
        result |= n.scene_node->rendering_strategies();
    }
    for (const auto& [_, n] : aggregate_children_) {
        result |= n.scene_node->rendering_strategies();
    }
    for (const auto& [_, n] : instances_children_) {
        result |= n.scene_node->rendering_strategies();
    }
    return result;
}

bool SceneNode::requires_render_pass(ExternalRenderPassType render_pass) const {
    std::shared_lock lock{ mutex_ };
    for (const auto& [_, r] : renderables_) {
        if ((*r)->requires_render_pass(render_pass)) {
            return true;
        }
    }
    for (const auto& [_, n] : children_) {
        if (n.scene_node->requires_render_pass(render_pass)) {
            return true;
        }
    }
    return false;
}

void SceneNode::render(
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
    SceneNodeVisibility visibility) const
{
    if (!is_visible_for_user(frame_id.external_render_pass.observer)) {
        throw std::runtime_error("Attempt to render a node that is not visible for the specified user");
    }
    auto child_m = relative_model_matrix(frame_id.external_render_pass.time);
    std::shared_lock lock{ mutex_ };
    if (shutdown_phase() != ShutdownPhase::NONE) {
        return;
    }
    if (state_ == SceneNodeState::DETACHED) {
        throw std::runtime_error("Cannot render detached node");
    }
    auto visit_node_hiders = [&](const auto& avail){
        for (const auto& nh : avail) {
            // Note that the INodeHider may depend on this function being called,
            // so there should not be any additional check above this line.
            if (nh->node_shall_be_hidden(camera_node, frame_id.external_render_pass)) {
                visibility = SceneNodeVisibility::INVISIBLE;
            }
        }
    };
    if (auto avail = node_hiders_.find(nullptr); avail != node_hiders_.end()) {
        visit_node_hiders(avail->second);
    }
    if (frame_id.external_render_pass.renderable_scene != nullptr) {
        if (auto avail = node_hiders_.find(frame_id.external_render_pass.renderable_scene); avail != node_hiders_.end()) {
            visit_node_hiders(avail->second);
        }
    }
    // OpenGL matrices are transposed in memory,
    // https://stackoverflow.com/a/17718408/2292832.
    // "Note that post-multiplying with column-major matrices
    // produces the same result as pre-multiplying with
    // row-major matrices."
    FixedArray<ScenePos, 4, 4> mvp = dot2d(parent_mvp, child_m.affine());
    auto m = parent_m * child_m;
    const std::shared_ptr<const AnimationState>& estate = animation_state_ != nullptr
        ? animation_state_
        : animation_state;
    std::list<std::shared_ptr<const ColorStyle>> ecolor_styles = color_styles;
    ecolor_styles.insert(
        ecolor_styles.end(),
        color_styles_.begin(),
        color_styles_.end());
    if (visibility == SceneNodeVisibility::VISIBLE) {
        DynamicStyle dynamic_style{dynamic_lights == nullptr
            ? fixed_zeros<float, 3>()
            : dynamic_lights->get_color(m.t) };
        for (const auto& [n, r] : renderables_) {
            OptionalUnlockGuard ulock{ lock, state_ == SceneNodeState::STATIC };
            if ((*r)->requires_render_pass(frame_id.external_render_pass.pass)) {
                (*r)->render(
                    mvp,
                    m,
                    iv,
                    &dynamic_style,
                    lights,
                    skidmarks,
                    scene_graph_config,
                    render_config,
                    { frame_id, InternalRenderPass::INITIAL },
                    estate.get(),
                    r->style(ecolor_styles, n));
            }
            auto bp = (*r)->required_blending_passes(frame_id.external_render_pass.pass);
            if (any(bp & BlendingPassType::EARLY)) {
                blended.early.list.emplace_back(
                    r,
                    n,
                    mvp,
                    m,
                    estate,
                    ecolor_styles);
            }
            if (any(bp & BlendingPassType::LATE)) {
                blended.late.list.emplace_back(
                    r,
                    n,
                    mvp,
                    m,
                    estate,
                    ecolor_styles);
            }
        }
    }
    for (const auto& [n, c] : children_) {
        if (!c.scene_node->is_visible_for_user(frame_id.external_render_pass.observer)) {
            continue;
        }
        OptionalUnlockGuard ulock{ lock, state_ == SceneNodeState::STATIC };
        try {
            c.scene_node->render(
                mvp,
                m,
                iv,
                camera_node,
                dynamic_lights,
                lights,
                skidmarks,
                blended,
                render_config,
                scene_graph_config,
                frame_id,
                estate,
                ecolor_styles,
                visibility);
        } catch (const std::runtime_error& e) {
            throw std::runtime_error("Could not render \"" + *n + "\": " + e.what());
        }
    }
}

void SceneNode::append_sorted_aggregates_to_queue(
    const FixedArray<ScenePos, 4, 4>& parent_mvp,
    const TransformationMatrix<float, ScenePos, 3>& parent_m,
    const FixedArray<ScenePos, 3>& offset,
    std::list<std::pair<float, std::shared_ptr<ColoredVertexArray<float>>>>& aggregate_queue,
    const SceneGraphConfig& scene_graph_config,
    const ExternalRenderPass& external_render_pass) const
{
    auto child_m = relative_model_matrix(external_render_pass.time);
    std::shared_lock lock{ mutex_ };
    if (state_ != SceneNodeState::STATIC) {
        throw std::runtime_error("Cannot append sorted aggregates to queue for a non-static node");
    }
    // OpenGL matrices are transposed in memory,
    // https://stackoverflow.com/a/17718408/2292832.
    // "Note that post-multiplying with column-major matrices
    // produces the same result as pre-multiplying with
    // row-major matrices."
    FixedArray<ScenePos, 4, 4> mvp = dot2d(parent_mvp, child_m.affine());
    auto m = parent_m * child_m;
    for (const auto& [_, r] : un_guarded_iterator(renderables_, lock)) {
        (*r)->append_sorted_aggregates_to_queue(mvp, m, offset, scene_graph_config, external_render_pass, aggregate_queue);
    }
    for (const auto& [_, c] : un_guarded_iterator(children_, lock)) {
        c.scene_node->append_sorted_aggregates_to_queue(mvp, m, offset, aggregate_queue, scene_graph_config, external_render_pass);
    }
    for (const auto& [_, a] : un_guarded_iterator(aggregate_children_, lock)) {
        a.scene_node->append_sorted_aggregates_to_queue(mvp, m, offset, aggregate_queue, scene_graph_config, external_render_pass);
    }
}

void SceneNode::append_large_aggregates_to_queue(
    const TransformationMatrix<float, ScenePos, 3>& parent_m,
    const FixedArray<ScenePos, 3>& offset,
    std::list<std::shared_ptr<ColoredVertexArray<float>>>& aggregate_queue,
    const SceneGraphConfig& scene_graph_config) const
{
    TransformationMatrix<float, ScenePos, 3> m = parent_m * relative_model_matrix();
    std::shared_lock lock{ mutex_ };
    if (state_ != SceneNodeState::STATIC) {
        throw std::runtime_error("Cannot append large aggregates to queue for a non-static node");
    }
    for (const auto& [_, r] : un_guarded_iterator(renderables_, lock)) {
        (*r)->append_large_aggregates_to_queue(m, offset, scene_graph_config, aggregate_queue);
    }
    for (const auto& [_, c] : un_guarded_iterator(children_, lock)) {
        c.scene_node->append_large_aggregates_to_queue(m, offset, aggregate_queue, scene_graph_config);
    }
    for (const auto& [_, a] : un_guarded_iterator(aggregate_children_, lock)) {
        a.scene_node->append_large_aggregates_to_queue(m, offset, aggregate_queue, scene_graph_config);
    }
}

void SceneNode::append_small_instances_to_queue(
    const FixedArray<ScenePos, 4, 4>& parent_mvp,
    const TransformationMatrix<float, ScenePos, 3>& parent_m,
    const TransformationMatrix<float, ScenePos, 3>& iv,
    const FixedArray<ScenePos, 3>& offset,
    const PositionAndYAngleAndBillboardId<CompressedScenePos>& delta_pose,
    SmallInstancesQueues& instances_queues,
    const SceneGraphConfig& scene_graph_config,
    ExternalRenderPassType external_render_pass) const
{
    TransformationMatrix<float, ScenePos, 3> rel = relative_model_matrix();
    std::shared_lock lock{ mutex_ };
    if (state_ != SceneNodeState::STATIC) {
        throw std::runtime_error("Cannot append small instances to queue for a non-static node");
    }
    rel.t += delta_pose.position.casted<ScenePos>();
    if (delta_pose.yangle != 0) {
        rel.R = dot2d(rel.R, rodrigues2(FixedArray<float, 3>{0.f, 1.f, 0.f}, delta_pose.yangle));
    }
    FixedArray<ScenePos, 4, 4> mvp = dot2d(parent_mvp, rel.affine());
    TransformationMatrix<float, ScenePos, 3> m = parent_m * rel;
    for (const auto& [_, r] : un_guarded_iterator(renderables_, lock)) {
        (*r)->append_sorted_instances_to_queue(mvp, m, iv, offset, delta_pose.billboard_id, scene_graph_config, instances_queues);
    }
    for (const auto& [_, c] : un_guarded_iterator(children_, lock)) {
        c.scene_node->append_small_instances_to_queue(
            mvp, m, iv, offset, PositionAndYAngleAndBillboardId{ fixed_zeros<CompressedScenePos, 3>(), BILLBOARD_ID_NONE, 0.f },
            instances_queues, scene_graph_config, external_render_pass);
    }
    for (const auto& [_, i] : un_guarded_iterator(instances_children_, lock)) {
        std::shared_lock ilock{ i.mutex };
        auto preload = any(external_render_pass & ExternalRenderPassType::PRELOAD_MASK);
        // The transformation is swapped, meaning
        // y = P * V * M * INSTANCE * NODE * x.
        for (const auto& j : un_guarded_iterator(i.large_instances, ilock)) {
            i.scene_node->append_small_instances_to_queue(mvp, m, iv, offset, j, instances_queues, scene_graph_config, external_render_pass);
            if (preload) {
                break;
            }
        }
        if (!i.small_instances.empty()) {
            auto visit_nodes = [&](const auto& func1, const auto& func2) {
                if (preload) {
                    i.small_instances.visit_all(func1, func2);
                } else {
                    auto camera_position = m.inverted_scaled().transform(iv.t);
                    i.small_instances.visit(
                        AxisAlignedBoundingBox<CompressedScenePos, 3>::from_center_and_radius(camera_position.casted<CompressedScenePos>(), i.max_center_distance),
                        func1,
                        func2);
                }
            };
            visit_nodes(
                [&, &i = i](const PositionAndYAngleAndBillboardId<CompressedScenePos>& j) {
                    UnlockGuard ulock{ ilock };
                    i.scene_node->append_small_instances_to_queue(mvp, m, iv, offset, j, instances_queues, scene_graph_config, external_render_pass);
                    return !preload;
                },
                [&, &i = i](const PositionAndBillboardId<CompressedScenePos>& j) {
                    UnlockGuard ulock{ ilock };
                    i.scene_node->append_small_instances_to_queue(
                        mvp, m, iv, offset, {j.position, j.billboard_id, 0.f},
                        instances_queues, scene_graph_config, external_render_pass);
                    return !preload;
                });
        }
    }
}

void SceneNode::append_large_instances_to_queue(
    const FixedArray<ScenePos, 4, 4>& parent_mvp,
    const TransformationMatrix<float, ScenePos, 3>& parent_m,
    const FixedArray<ScenePos, 3>& offset,
    const PositionAndYAngleAndBillboardId<CompressedScenePos>& delta_pose,
    LargeInstancesQueue& instances_queue,
    const SceneGraphConfig& scene_graph_config,
    ExternalRenderPassType external_render_pass) const
{
    TransformationMatrix<float, ScenePos, 3> rel = relative_model_matrix();
    std::shared_lock lock{ mutex_ };
    if (state_ != SceneNodeState::STATIC) {
        throw std::runtime_error("Cannot append large instances to queue for a non-static node");
    }
    rel.t += delta_pose.position.casted<ScenePos>();
    if (delta_pose.yangle != 0) {
        rel.R = dot2d(rel.R, rodrigues2(FixedArray<float, 3>{0.f, 1.f, 0.f}, delta_pose.yangle));
    }
    FixedArray<ScenePos, 4, 4> mvp = dot2d(parent_mvp, rel.affine());
    TransformationMatrix<float, ScenePos, 3> m = parent_m * rel;
    for (const auto& [_, r] : un_guarded_iterator(renderables_, lock)) {
        (*r)->append_large_instances_to_queue(mvp, m, offset, delta_pose.billboard_id, scene_graph_config, instances_queue);
    }
    for (const auto& [_, c] : un_guarded_iterator(children_, lock)) {
        c.scene_node->append_large_instances_to_queue(
            mvp, m, offset, PositionAndYAngleAndBillboardId{fixed_zeros<CompressedScenePos, 3>(),
            BILLBOARD_ID_NONE, 0.f}, instances_queue, scene_graph_config, external_render_pass);
    }
    for (const auto& [_, i] : un_guarded_iterator(instances_children_, lock)) {
        std::shared_lock ilock{ i.mutex };
        auto preload = any(external_render_pass & ExternalRenderPassType::PRELOAD_MASK);
        // The transformation is swapped, meaning
        // y = P * V * M * INSTANCE * NODE * x.
        for (const auto& j : un_guarded_iterator(i.large_instances, ilock)) {
            i.scene_node->append_large_instances_to_queue(mvp, m, offset, j, instances_queue, scene_graph_config, external_render_pass);
            if (preload) {
                break;
            }
        }
        i.small_instances.visit_all(
            [&, &i=i](const auto& j){
                UnlockGuard ulock{ ilock };
                i.scene_node->append_large_instances_to_queue(
                    mvp, m, offset, j.payload(),
                    instances_queue, scene_graph_config, external_render_pass);
                return !preload;
            },
            [&, &i=i](const auto& j){
                UnlockGuard ulock{ ilock };
                const auto& J = j.payload();
                i.scene_node->append_large_instances_to_queue(
                    mvp, m, offset, {J.position, J.billboard_id, 0.f},
                    instances_queue, scene_graph_config, external_render_pass);
                return !preload;
            });
    }
}

void SceneNode::append_physics_to_queue(
    const TransformationMatrix<float, ScenePos, 3>& parent_m,
    const PositionAndYAngleAndBillboardId<CompressedScenePos>& delta_pose,
    std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<ColoredVertexArray<float>>>>& float_queue,
    std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<ColoredVertexArray<CompressedScenePos>>>>& double_queue) const
{
    TransformationMatrix<float, ScenePos, 3> rel = relative_model_matrix();
    std::shared_lock lock{ mutex_ };
    if (state_ != SceneNodeState::STATIC) {
        throw std::runtime_error("Cannot append physics to queue for a non-static node. State: " + std::to_string((int)state_));
    }
    rel.t += delta_pose.position.casted<ScenePos>();
    if (delta_pose.yangle != 0) {
        rel.R = dot2d(rel.R, rodrigues2(FixedArray<float, 3>{0.f, 1.f, 0.f}, delta_pose.yangle));
    }
    TransformationMatrix<float, ScenePos, 3> m = parent_m * rel;
    for (const auto& [_, r] : un_guarded_iterator(renderables_, lock)) {
        std::list<std::shared_ptr<ColoredVertexArray<float>>> float_q;
        std::list<std::shared_ptr<ColoredVertexArray<CompressedScenePos>>> double_q;
        (*r)->append_physics_to_queue(float_q, double_q);
        for (const auto& cva : float_q) {
            float_queue.emplace_back(m, cva);
        }
        for (const auto& cva : double_q) {
            double_queue.emplace_back(m, cva);
        }
    }
    auto zero = PositionAndYAngleAndBillboardId{fixed_zeros<CompressedScenePos, 3>(), BILLBOARD_ID_NONE, 0.f};
    for (const auto& [_, c] : un_guarded_iterator(children_, lock)) {
        c.scene_node->append_physics_to_queue(m, zero, float_queue, double_queue);
    }
    for (const auto& [_, c] : un_guarded_iterator(aggregate_children_, lock)) {
        c.scene_node->append_physics_to_queue(m, zero, float_queue, double_queue);
    }
    auto append_instances_children = [&](
        const StringWithHashUnorderedMap<SceneNodeInstances>& instances_children)
    {
        for (const auto& [_, i] : un_guarded_iterator(instances_children, lock)) {
            std::shared_lock ilock{ i.mutex };
            // The transformation is swapped, meaning
            // y = P * V * M * INSTANCE * NODE * x.
            for (const auto& j : un_guarded_iterator(i.large_instances, ilock)) {
                i.scene_node->append_physics_to_queue(m, j, float_queue, double_queue);
            }
            if (!i.small_instances.empty()) {
                i.small_instances.visit_all(
                    [&, &i = i](const PositionAndYAngleAndBillboardId<CompressedScenePos>& j) {
                        UnlockGuard ulock{ ilock };
                        i.scene_node->append_physics_to_queue(m, j, float_queue, double_queue);
                        return true;
                    },
                    [&, &i = i](const PositionAndBillboardId<CompressedScenePos>& j) {
                        UnlockGuard ulock{ ilock };
                        i.scene_node->append_physics_to_queue(m, {j.position, j.billboard_id, 0.f}, float_queue, double_queue);
                        return true;
                    });
            }
        }
    };
    append_instances_children(instances_children_);
    append_instances_children(collide_only_instances_children_);
}

void SceneNode::append_lights_to_queue(
    const TransformationMatrix<float, ScenePos, 3>& parent_m,
    std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<Light>>>& lights) const
{
    TransformationMatrix<float, ScenePos, 3> m = parent_m * relative_model_matrix();
    std::shared_lock lock{ mutex_ };
    for (const auto& l : lights_) {
        lights.emplace_back(m, l);
    }
    for (const auto& [_, c] : children_) {
        OptionalUnlockGuard ulock{ lock, state_ == SceneNodeState::STATIC };
        c.scene_node->append_lights_to_queue(m, lights);
    }
}

void SceneNode::append_skidmarks_to_queue(
    const TransformationMatrix<float, ScenePos, 3>& parent_m,
    std::list<std::pair<TransformationMatrix<float, ScenePos, 3>, std::shared_ptr<Skidmark>>>& skidmarks) const
{
    TransformationMatrix<float, ScenePos, 3> m = parent_m * relative_model_matrix();
    std::shared_lock lock{ mutex_ };
    for (const auto& s : skidmarks_) {
        skidmarks.push_back(std::make_pair(m, s));
    }
    for (const auto& [_, c] : children_) {
        OptionalUnlockGuard ulock{ lock, state_ == SceneNodeState::STATIC };
        c.scene_node->append_skidmarks_to_queue(m, skidmarks);
    }
}

const FixedArray<ScenePos, 3>& SceneNode::position() const {
    std::shared_lock lock{ pose_mutex_ };
    return trafo_.t;
}

FixedArray<float, 3> SceneNode::rotation() const {
    std::shared_lock lock{ pose_mutex_ };
    return matrix_2_tait_bryan_angles(rotation_matrix_);
}

float SceneNode::scale() const {
    std::shared_lock lock{ pose_mutex_ };
    return scale_;
}

void SceneNode::set_position(
    const FixedArray<ScenePos, 3>& position,
    const SceneTime& time)
{
    {
        std::scoped_lock lock{ mutex_ };
        if (state_ == SceneNodeState::STATIC) {
            throw std::runtime_error("Cannot set position for a static node");
        }
    }
    std::scoped_lock lock{ pose_mutex_ };
    trafo_.t = position;
    if (any(time.type() & SceneTimeType::INITIAL)) {
        trafo_history_.clear();
    }
    if (any(time.type() & SceneTimeType::WITH_TIME)) {
        if (interpolation_mode_ == PoseInterpolationMode::DISABLED) {
            throw std::runtime_error("Attempt to set interpolated position of a node with interpolation disabled");
        }
        trafo_history_.append(trafo_, time.time());
    }
}

void SceneNode::set_rotation(
    const FixedArray<float, 3>& rotation,
    const SceneTime& time)
{
    {
        std::scoped_lock lock{ mutex_ };
        if (state_ == SceneNodeState::STATIC) {
            throw std::runtime_error("Cannot set rotation for a static node");
        }
    }
    std::scoped_lock lock{ pose_mutex_ };
    trafo_.q = Quaternion<float>::from_tait_bryan_angles(rotation);
    rotation_matrix_ = tait_bryan_angles_2_matrix(rotation);
    if (any(time.type() & SceneTimeType::INITIAL)) {
        trafo_history_.clear();
    }
    if (any(time.type() & SceneTimeType::WITH_TIME)) {
        if (interpolation_mode_ == PoseInterpolationMode::DISABLED) {
            throw std::runtime_error("Attempt to set interpolated rotation of a node with interpolation disabled");
        }
        trafo_history_.append(trafo_, time.time());
    }
}

void SceneNode::set_scale(float scale)
{
    std::scoped_lock lock{ pose_mutex_ };
    if (state_ == SceneNodeState::STATIC) {
        throw std::runtime_error("Cannot set scale for a static node");
    }
    scale_ = scale;
}

void SceneNode::set_relative_pose(
    const FixedArray<ScenePos, 3>& position,
    const FixedArray<float, 3>& rotation,
    float scale,
    const SceneTime& time)
{
    std::scoped_lock lock{ pose_mutex_ };
    set_position(position, SceneTime::successor());
    set_rotation(rotation, SceneTime::successor());
    set_scale(scale);
    if (any(time.type() & SceneTimeType::INITIAL)) {
        trafo_history_.clear();
    }
    if (any(time.type() & SceneTimeType::WITH_TIME)) {
        if (interpolation_mode_ == PoseInterpolationMode::DISABLED) {
            throw std::runtime_error("Attempt to set interpolated position of a node with interpolation disabled");
        }
        trafo_history_.append(trafo_, time.time());
    }
}

TransformationMatrix<float, ScenePos, 3> SceneNode::relative_model_matrix(std::chrono::steady_clock::time_point time) const {
    std::shared_lock lock{ pose_mutex_ };
    if (trafo_history_invalidated_ && (time != std::chrono::steady_clock::time_point())) {
        throw std::runtime_error("Attempt to access invalidated transformation");
    }
    if ((time == std::chrono::steady_clock::time_point()) ||
        (interpolation_mode_ == PoseInterpolationMode::DISABLED))
    {
        return TransformationMatrix{rotation_matrix_ * scale_, trafo_.t};
    } else {
        auto res = trafo_history_.empty() ? trafo_ : trafo_history_.get(time);
        return TransformationMatrix{res.q.to_rotation_matrix() * scale_, res.t};
    }
}

TransformationMatrix<float, ScenePos, 3> SceneNode::absolute_model_matrix(std::chrono::steady_clock::time_point time) const
{
    auto result = relative_model_matrix(time);
    // if (state_ == SceneNodeState::DYNAMIC) {
    //     scene_->delete_node_mutex().notify_reading();
    // }
    if (has_parent()) {
        return parent_->absolute_model_matrix(time) * result;
    } else {
        return result;
    }
}

TransformationMatrix<float, ScenePos, 3> SceneNode::relative_view_matrix(std::chrono::steady_clock::time_point time) const {
    std::shared_lock lock{ pose_mutex_ };
    if (trafo_history_invalidated_ && (time != std::chrono::steady_clock::time_point())) {
        throw std::runtime_error("Attempt to access invalidated transformation");
    }
    if ((time == std::chrono::steady_clock::time_point()) ||
        (interpolation_mode_ == PoseInterpolationMode::DISABLED))
    {
        return TransformationMatrix<float, ScenePos, 3>::inverse(rotation_matrix_ / scale_, trafo_.t);
    } else {
        auto res = trafo_history_.empty() ? trafo_ : trafo_history_.get(time);
        return TransformationMatrix<float, ScenePos, 3>::inverse(res.q.to_rotation_matrix() / scale_, res.t);
    }
}

TransformationMatrix<float, ScenePos, 3> SceneNode::absolute_view_matrix(std::chrono::steady_clock::time_point time) const {
    auto result = relative_view_matrix(time);
    // if (state_ == SceneNodeState::DYNAMIC) {
    //     scene_->delete_node_mutex().notify_reading();
    // }
    if (has_parent()) {
        return result * parent_->absolute_view_matrix(time);
    } else {
        return result;
    }
}

Bijection<TransformationMatrix<float, ScenePos, 3>> SceneNode::relative_bijection(
    std::chrono::steady_clock::time_point time) const
{
    std::shared_lock lock{ pose_mutex_ };
    return {
        .model = relative_model_matrix(time),
        .view = relative_view_matrix(time)
    };
}

Bijection<TransformationMatrix<float, ScenePos, 3>> SceneNode::absolute_bijection(
    std::chrono::steady_clock::time_point time) const
{
    auto result = relative_bijection(time);
    if (has_parent()) {
        return parent_->absolute_bijection(time) * result;
    } else {
        return result;
    }
}

FixedArray<float, 3> SceneNode::velocity(
    std::chrono::steady_clock::time_point time,
    std::chrono::steady_clock::duration dt) const
{
    std::shared_lock lock{ pose_mutex_ };
    auto p0 = absolute_model_matrix(time - dt);
    auto p1 = absolute_model_matrix(time + dt);
    return (p1.t - p0.t).casted<float>() / (2.f * std::chrono::duration<float>{dt}.count() * seconds);
}

void SceneNode::set_absolute_pose(
    const FixedArray<ScenePos, 3>& position,
    const FixedArray<float, 3>& rotation,
    float scale,
    const SceneTime& time)
{
    std::scoped_lock lock{ pose_mutex_ };
    if (parent_ == nullptr) {
        set_relative_pose(
            position,
            rotation,
            scale,
            time);
    } else {
        auto p_v = parent_->absolute_view_matrix();
        auto m = TransformationMatrix<float, ScenePos, 3>{
            tait_bryan_angles_2_matrix(rotation) * scale,
            position};
        auto rel_trafo = p_v * m;
        float rel_scale = rel_trafo.get_scale();
        set_relative_pose(
            rel_trafo.t,
            matrix_2_tait_bryan_angles(rel_trafo.R / rel_scale),
            rel_scale,
            time);
    }
}

ExtremalAxisAlignedBoundingBox<CompressedScenePos, 3> SceneNode::relative_aabb() const {
    std::shared_lock lock{ mutex_ };
    ExtremalAxisAlignedBoundingBox<CompressedScenePos, 3> result = ExtremalBoundingVolume::EMPTY;
    for (const auto& [_, r] : renderables_) {
        result.extend((*r)->aabb());
    }
    for (const auto& [_, c] : children_) {
        auto cb = c.scene_node->relative_aabb();
        if (cb.full()) {
            return ExtremalBoundingVolume::FULL;
        } else if (!cb.empty()) {
            auto m = c.scene_node->relative_model_matrix();
            result.extend(cb.data().transformed(m));
        }
    }
    return result;
}

ExtremalBoundingSphere<CompressedScenePos, 3> SceneNode::relative_bounding_sphere(RenderableFilter filter) const {
    std::shared_lock lock{ mutex_ };
    ExtremalBoundingSphere<CompressedScenePos, 3> result = ExtremalBoundingVolume::EMPTY;
    for (const auto& [_, r] : renderables_) {
        result.extend((*r)->bounding_sphere(filter));
    }
    for (const auto& [_, c] : children_) {
        auto cb = c.scene_node->relative_bounding_sphere(filter);
        if (cb.full()) {
            return ExtremalBoundingVolume::FULL;
        } else if (!cb.empty()) {
            auto m = c.scene_node->relative_model_matrix();
            result.extend(cb.data().transformed(m));
        }
    }
    return result;
}

ScenePos SceneNode::max_center_distance2(BillboardId billboard_id) const {
    std::shared_lock lock{ mutex_ };
    if (!instances_children_.empty()) {
        return INFINITY;
    }
    ScenePos result = 0.;
    for (const auto& [_, r] : renderables_) {
        result = std::max(result, (*r)->max_center_distance2(billboard_id));
    }
    for (const auto& [_, c] : children_) {
        auto cb = c.scene_node->max_center_distance2(BILLBOARD_ID_NONE);
        if (cb == INFINITY) {
            return INFINITY;
        }
        if (cb != 0.f) {
            auto m = c.scene_node->relative_model_matrix();
            if (any(m.t != ScenePos(0))) {
                throw std::runtime_error("Detected node translation in max_center_distance");
            }
            result = std::max(result, cb);
        }
    }
    return result;
}

void SceneNode::print(std::ostream& ostr, size_t recursion_depth) const {
    std::shared_lock lock{ mutex_ };
    std::string ind0(3 * recursion_depth, '-');
    std::string ind1(3 * recursion_depth + 1, '-');
    std::string ind2(3 * recursion_depth + 2, '-');
    ostr << " " << ind0 << " Node\n";
    ostr << " " << ind1 << " Position " << position() << '\n';
    ostr << " " << ind1 << " Rotation " << rotation() << '\n';
    if (!renderables_.empty()) {
        ostr << " " << ind1 << " Renderables (" << renderables_.size() << ")\n";
        for (const auto& [n, r] : renderables_) {
            ostr << " " << ind2 << " " << *n << '\n';
            (*r)->print_stats(ostr);
        }
    }
    if (!children_.empty()) {
        ostr << " " << ind1 << " Children (" << children_.size() << ")\n";
        for (const auto& [n, c] : children_) {
            ostr << " " << ind2 << " " << *n << " #" << c.scene_node->nreferences() << '\n';
            c.scene_node->print(ostr, recursion_depth + 1);
        }
    }
    if (!aggregate_children_.empty()) {
        ostr << " " << ind1 << " Aggregates (" << aggregate_children_.size() << ")\n";
        for (const auto& [n, c] : aggregate_children_) {
            ostr << " " << ind2 << " " << *n << " #" << c.scene_node->nreferences() << '\n';
            c.scene_node->print(ostr, recursion_depth + 1);
        }
    }
    if (!instances_children_.empty()) {
        ostr << " " << ind1 << " Instances (" << instances_children_.size() << ")\n";
        for (const auto& [n, c] : instances_children_) {
            ostr << " " << ind2 << " " << *n << " #" << c.scene_node->nreferences() <<
                " #small=" << c.small_instances.size() <<
                " #large=" << c.large_instances.size() << '\n';
            c.scene_node->print(ostr, recursion_depth + 1);
        }
    }
    if (!collide_only_instances_children_.empty()) {
        ostr << " " << ind1 << " Collide-only instances (" << collide_only_instances_children_.size() << ")\n";
        for (const auto& [n, c] : collide_only_instances_children_) {
            ostr << " " << ind2 << " " << *n << " #" << c.scene_node->nreferences() <<
                " #small=" << c.small_instances.size() <<
                " #large=" << c.large_instances.size() << '\n';
            c.scene_node->print(ostr, recursion_depth + 1);
        }
    }
    ostr << " " << ind0 << " End\n";
}

void SceneNode::set_scene_and_state(const DanglingBaseClassRef<Scene>& scene, SceneNodeState state) {
    std::scoped_lock lock{ mutex_ };
    set_scene_and_state_unsafe(scene, state);
}

SceneNodeState SceneNode::state() const {
    return state_;
}

void SceneNode::set_scene_and_state_unsafe(const DanglingBaseClassRef<Scene>& scene, SceneNodeState state) {
    if (scene_ != nullptr) {
        throw std::runtime_error("Scene node already has a scene");
    }
    if (state_ != SceneNodeState::DETACHED) {
        throw std::runtime_error("Node state already set");
    }
    if (state == SceneNodeState::DETACHED) {
        throw std::runtime_error("Cannot set node state to \"detached\"");
    }
    if ((state == SceneNodeState::STATIC) && (interpolation_mode_ == PoseInterpolationMode::ENABLED)) {
        throw std::runtime_error("Static node requires disabled pose interpolation");
    }
    for (auto& [_, c] : children_) {
        c.scene_node->set_scene_and_state(scene, state);
    }
    for (auto& [_, c] : aggregate_children_) {
        c.scene_node->set_scene_and_state(scene, state);
    }
    for (auto& [_, c] : instances_children_) {
        c.scene_node->set_scene_and_state(scene, state);
    }
    for (auto& [_, c] : collide_only_instances_children_) {
        c.scene_node->set_scene_and_state(scene, state);
    }
    scene_ = scene.ptr();
    state_ = state;
}

DanglingBaseClassRef<Scene> SceneNode::scene() {
    std::shared_lock lock{ mutex_ };
    if (scene_ == nullptr) {
        throw std::runtime_error("Scene not set");
    }
    return *scene_;
}

DanglingBaseClassRef<const Scene> SceneNode::scene() const {
    return const_cast<SceneNode*>(this)->scene();
}

void SceneNode::set_debug_message(std::string message) {
    std::scoped_lock lock{ mutex_ };
    debug_message_ = message;
}

std::string SceneNode::debug_message() const {
    std::shared_lock lock{ mutex_ };
    return debug_message_;
}

PoseInterpolationMode SceneNode::pose_interpolation_mode() const {
    std::shared_lock lock{ mutex_ };
    return interpolation_mode_;
}

SceneNodeDomain SceneNode::domain() const {
    std::shared_lock lock{ mutex_ };
    return domain_;
}

void SceneNode::invalidate_transformation_history() {
    std::scoped_lock lock{ pose_mutex_ };
    trafo_history_invalidated_ = true;
}

bool SceneNode::transformation_history_invalidated() const {
    std::scoped_lock lock{ pose_mutex_ };
    return trafo_history_invalidated_;
}

void SceneNode::clear_transformation_history()
{
    if (parent_ == nullptr) {
        clear_transformation_history(TransformationMatrix<float, ScenePos, 3>::identity());
    } else {
        clear_transformation_history(parent_->absolute_model_matrix());
    }
}

bool SceneNode::transformation_history_empty() const {
    std::shared_lock lock{ pose_mutex_ };
    return trafo_history_.empty();
}

void SceneNode::clear_transformation_history(
    const TransformationMatrix<float, ScenePos, 3>& parent_m)
{
    auto child_m = relative_model_matrix();
    std::scoped_lock lock{ mutex_ };
    if (state_ == SceneNodeState::STATIC) {
        throw std::runtime_error("Cannot clear transformation history of a static node");
    }
    auto m = parent_m * child_m;
    if (absolute_movable_ != nullptr) {
        absolute_movable_->set_absolute_model_matrix(m, CURRENT_SOURCE_LOCATION);
    }
    set_absolute_pose(m.t, matrix_2_tait_bryan_angles(m.R), scale_, SceneTime::initial());
    for (const auto& [_, c] : children_) {
        c.scene_node->clear_transformation_history(m);
    }
}

std::ostream& Mlib::operator << (std::ostream& ostr, DanglingBaseClassPtr<const SceneNode> node) {
    if (node != nullptr) {
        node->print(ostr);
    } else {
        ostr << "<null node>\n";
    }
    return ostr;
}
