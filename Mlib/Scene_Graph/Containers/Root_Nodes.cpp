#include "Root_Nodes.hpp"
#include <Mlib/Geometry/Primitives/Intersectable_Point.hpp>
#include <Mlib/Memory/Recursive_Deletion.hpp>
#include <Mlib/Os/Threads/Throwing_Lock_Guard.hpp>
#include <Mlib/Os/Threads/Unlock_Guard.hpp>
#include <Mlib/Scene_Config/Bvh_Config.hpp>
#include <Mlib/Scene_Graph/Containers/Scene.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <iostream>
#include <stdexcept>

namespace Mlib {

struct RootNodeInfo {
    std::unique_ptr<SceneNode> ptr;
    // ScenePos max_center_distance;
};

}

using namespace Mlib;

RootNodes::RootNodes(const DanglingBaseClassRef<Scene>& scene)
    : scene_{ scene }
    , invisible_static_nodes_{ "Invisible static nodes" }
    , default_nodes_map_{ "Default nodes" }
    , small_static_nodes_bvh_{ fixed_full<ScenePos, 3>(5), BVH_LEVELS_5 }
    , node_container_{ "Node container" }
    , emptying_trash_can_{ false }
{}

RootNodes::~RootNodes() {
    clear();
    if (!trash_can_.empty()) {
        verbose_abort("RootNodes dtor: Trash-can not empty after clear");
    }
    if (!default_map_trash_can_.empty()) {
        verbose_abort("RootNodes dtor: Default-map trash-can not empty after clear");
    }
}

RootNodes::DefaultNodesMap& RootNodes::default_nodes() {
    return default_nodes_map_;
}

bool RootNodes::visit_all(const std::function<bool(const DanglingBaseClassRef<const SceneNode>&)>& op) const
{
    for (const auto& [_, node] : default_nodes_map_) {
        if (!op(node)) {
            return false;
        }
    }
    for (const auto& [_, node] : invisible_static_nodes_) {
        if (!op(node)) {
            return false;
        }
    }
    return small_static_nodes_bvh_.visit_all([&op](const auto& d) { return op(d.payload()); });
}

bool RootNodes::visit(
    const FixedArray<ScenePos, 3>& position,
    const std::function<bool(const DanglingBaseClassRef<const SceneNode>&)>& op) const
{
    for (const auto& [_, node] : default_nodes_map_) {
        if (!op(node)) {
            return false;
        }
    }
    return small_static_nodes_bvh_.visit(
        IntersectablePoint{ position },
        op);
}

void RootNodes::clear() {
    ThrowingLockGuard delete_lock{scene_->delete_node_mutex};
    small_static_nodes_bvh_.clear();
    invisible_static_nodes_.clear();
    default_nodes_map_.clear();
    clear_map_recursively(
        node_container_,
        [this](const auto& node){
            if (node.mapped().ptr->shutdown_phase() != ShutdownPhase::NONE) {
                verbose_abort("Node \"" + *node.key() + "\" already shutting down");
            }
            node.mapped().ptr->shutdown();
            scene_->unregister_node(node.key());
            trash_can_.push_back(std::move(node.mapped()));
            // linfo() << "add " << node.key();
        });
}

void RootNodes::add_root_node(
    const VariableAndHash<std::string>& name,
    std::unique_ptr<SceneNode>&& scene_node,
    SceneNodeState scene_node_state)
{
    if (node_container_.contains(name)) {
        throw std::runtime_error("Node \"" + *name + "\" already exists");
    }
    if (scene_node == nullptr) {
        throw std::runtime_error("add_root_node received nullptr");
    }
    bool is_static;
    switch (scene_node_state) {
    case SceneNodeState::STATIC:
        is_static = true;
        break;
    case SceneNodeState::DYNAMIC:
        is_static = false;
        break;
    default:
        throw std::runtime_error("Unsupported scene node state: " + std::to_string(int(scene_node_state)));
    }
    auto ref = DanglingBaseClassRef<SceneNode>{*scene_node, CURRENT_SOURCE_LOCATION};
    #ifdef WITHOUT_GRAPHICS
    auto md2 = 0.f;
    #else
    auto md2 = scene_node->max_center_distance2(BILLBOARD_ID_NONE);
    #endif
    scene_->register_node(name, ref);
    try {
        scene_node->set_scene_and_state(scene_, scene_node_state);
    } catch (const std::runtime_error& e) {
        scene_->unregister_node(name);
        throw;
    }
    if (!node_container_.try_emplace(name, std::move(scene_node)).second) {
        verbose_abort("Could not insert into node container: \"" + *name + '"');
    }
    if (is_static && (md2 != INFINITY)) {
        if (md2 != 0.f) {
            small_static_nodes_bvh_.insert(
                AxisAlignedBoundingBox<ScenePos, 3>::from_center_and_radius(ref->position(), std::sqrt(md2)),
                ref);
        } else if (!invisible_static_nodes_.try_emplace(name, ref).second) {
            verbose_abort("add_root_node could not insert node \"" + *name + '"');
        }
    } else if (!default_nodes_map_.try_emplace(name, ref).second) {
        verbose_abort("add_root_node could not insert node \"" + *name + '"');
    }
}

void RootNodes::move_node_to_bvh(const VariableAndHash<std::string>& name) {
    auto m = invisible_static_nodes_.extract(name);
    if (m.empty()) {
        throw std::runtime_error("Could not find non-BVH node with name \"" + *name + '"');
    }
    if (m.mapped().value->state() != SceneNodeState::STATIC) {
        invisible_static_nodes_.insert(std::move(m));
        throw std::runtime_error("Node \"" + *name + "\" is not static");
    }
    auto md2 = m.mapped().value->max_center_distance2(BILLBOARD_ID_NONE);
    if (md2 == 0.f) {
        invisible_static_nodes_.insert(std::move(m));
        throw std::runtime_error("Node \"" + *name + "\" has radius=0");
    }
    small_static_nodes_bvh_.insert(
        AxisAlignedBoundingBox<ScenePos, 3>::from_center_and_radius(m.mapped().value->position(), std::sqrt(md2)),
        m.mapped().value);
}

bool RootNodes::contains(const VariableAndHash<std::string>& name) const {
    ThrowingLockGuard delete_lock{scene_->delete_node_mutex}; 
    return node_container_.contains(name);
}

std::optional<DanglingBaseClassRef<SceneNode>> RootNodes::try_get(
    const VariableAndHash<std::string>& name,
    SourceLocation loc)
{
    std::shared_lock lock{ scene_->mutex_ };
    auto it = node_container_.try_get(name);
    if (it == nullptr) {
        return std::nullopt;
    }
    return DanglingBaseClassRef<SceneNode>{*it->ptr, loc};
}

size_t RootNodes::try_empty_the_trash_can() {
    ThrowingLockGuard delete_lock{scene_->delete_node_mutex};
    if (emptying_trash_can_) {
        throw std::runtime_error("Trash can is already being emptied");
    }
    emptying_trash_can_ = true;
    default_map_trash_can_.clear();
    for (auto it = trash_can_.begin(); it != trash_can_.end();) {
        auto c = it++;
        if (c->ptr->nreferences() == 0) {
            trash_can_.erase(c);
        }
    }
    emptying_trash_can_ = false;
    return trash_can_.size();
}

void RootNodes::print_trash_can_references() const {
    for (const auto& node : trash_can_) {
        node.ptr->print_references();
    }
}

void RootNodes::delete_root_node(const VariableAndHash<std::string>& name) {
    ThrowingLockGuard delete_lock{scene_->delete_node_mutex};
    if (scene_->mutex_.is_owner()) {
        verbose_abort("Node deleter already owns the lock. The UnlockGuard will have no effect");;
    }
    std::unique_lock lock{ scene_->mutex_ };
    auto it = node_container_.try_extract(name);
    if (it.empty()) {
        verbose_abort("RootNodes::delete_root_node: Could not find root node with name \"" + *name + '"');
    }
    if (it.mapped().ptr->shutdown_phase() == ShutdownPhase::NONE) {
        scene_->unregister_node(name);
        {
            auto dit = default_nodes_map_.try_extract(name);
            if (!dit.empty()) {
                small_static_nodes_bvh_.clear();
                default_map_trash_can_.push_back(std::move(dit));
            }
        }
        UnlockGuard ulock{ lock };
        it.mapped().ptr->shutdown();
        trash_can_.push_back(std::move(it.mapped()));
        // linfo() << "add " << &trash_can_.back() << " " << it->first;
    }
}

void RootNodes::delete_root_nodes(const Mlib::re::cregex& regex) {
    ThrowingLockGuard delete_lock{scene_->delete_node_mutex};
    if (scene_->mutex_.is_owner()) {
        verbose_abort("Node deleter already owns the lock. The UnlockGuard will have no effect");;
    }
    std::unique_lock lock{ scene_->mutex_ };
    scene_->unregister_nodes(regex);
    node_container_.erase_if([&](auto& n){
        if (Mlib::re::regex_match(*n.first, regex)) {
            if (default_nodes_map_.erase(n.first) == 0) {
                small_static_nodes_bvh_.clear();
            }
            UnlockGuard ulock{ lock };
            n.second.ptr->shutdown();
            // linfo() << "add " << n.second.ptr.get(CURRENT_SOURCE_LOCATION).get() << " " << n.first;
            trash_can_.push_back(std::move(n.second));
            return true;
        }
        return false;
    });
}

void RootNodes::print(std::ostream& ostr) const {
    ostr << " Invisible nodes: " << invisible_static_nodes_.size() << '\n';
    ostr << " Default nodes: " << default_nodes_map_.size() << '\n';
    ostr << " Small static nodes: " << small_static_nodes_bvh_.size() << '\n';
    ostr << " Node container\n";
    for (const auto& [k, v] : node_container_) {
        ostr << " " << *k << " #" << v.ptr->nreferences() << '\n';
        v.ptr->print(ostr, 2);
    }
}

std::ostream& Mlib::operator << (std::ostream& ostr, const RootNodes& root_nodes) {
    root_nodes.print(ostr);
    return ostr;
}
