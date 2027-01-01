#include "Keep_Offset_From_Movable.hpp"
#include <Mlib/Memory/Object_Pool.hpp>
#include <Mlib/Scene_Graph/Containers/Scene.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>

using namespace Mlib;

KeepOffsetFromMovable::KeepOffsetFromMovable(
    Scene& scene,
    VariableAndHash<std::string> follower_name,
    const DanglingBaseClassRef<SceneNode>& followed_node,
    const DanglingBaseClassRef<IAbsoluteMovable>& followed,
    const FixedArray<float, 3>& offset)
    : set_follower{ *this }
    , set_followed{ *this }
    , scene_{ scene }
    , follower_name_{ std::move(follower_name) }
    , followed_node_{ followed_node.ptr() }
    , followed_{ followed.ptr() }
    , offset_{ offset }
    , transformation_matrix_{ fixed_nans<float, 3, 3>(), fixed_nans<ScenePos, 3>() }
{}

KeepOffsetFromMovable::~KeepOffsetFromMovable()
{}

void KeepOffsetFromMovable::advance_time(float dt, const StaticWorld& world) {
    if (is_deactivated(0)) {
        return;
    }
    transformation_matrix_.t = followed_->get_new_absolute_model_matrix().t + offset_.casted<ScenePos>();
}

void KeepOffsetFromMovable::set_absolute_model_matrix(
    const TransformationMatrix<float, ScenePos, 3>& absolute_model_matrix,
    const SourceLocation& loc)
{
    transformation_matrix_ = absolute_model_matrix;
}

TransformationMatrix<float, ScenePos, 3> KeepOffsetFromMovable::get_new_absolute_model_matrix() const {
    return transformation_matrix_;
}

bool KeepOffsetFromMovable::is_deactivated(uint32_t rec) const {
    if (rec > 100) {
        throw std::runtime_error("KeepOffsetFromMovable::is_deactivated recursion depth exceeded");
    }
    if (followed_ == nullptr) {
        return true;
    }
    return followed_->is_deactivated(rec + 1);
}

void KeepOffsetFromMovable::notify_destroyed(SceneNode& destroyed_object) {
    if (&destroyed_object == followed_node_.get()) {
        followed_node_ = nullptr;
        followed_ = nullptr;
        if (!follower_name_->empty()) {
            VariableAndHash<std::string> fn = std::move(follower_name_);
            scene_.delete_root_node(fn);
        }
    } else {
        follower_name_ = VariableAndHash<std::string>();
        global_object_pool.remove(this);
    }
}

KeepOffsetFromMovableFollowerNodeSetter::KeepOffsetFromMovableFollowerNodeSetter(KeepOffsetFromMovable& keep_offset)
    : keep_offset_{ keep_offset }
    , removal_tokens_{ nullptr, CURRENT_SOURCE_LOCATION }
{}

void KeepOffsetFromMovableFollowerNodeSetter::set_scene_node(
    Scene& scene,
    const DanglingBaseClassRef<SceneNode>& node,
    VariableAndHash<std::string> node_name,
    SourceLocation loc)
{
    removal_tokens_.set(node->on_clear.early, loc);
    removal_tokens_.add([this, node](){
        keep_offset_.notify_destroyed(node.get());
    }, loc);
    node->set_absolute_movable({ keep_offset_, loc });
}

KeepOffsetFromMovableFollowedNodeSetter::KeepOffsetFromMovableFollowedNodeSetter(KeepOffsetFromMovable& keep_offset)
    : keep_offset_{ keep_offset }
    , removal_tokens_{ nullptr, CURRENT_SOURCE_LOCATION }
{}

void KeepOffsetFromMovableFollowedNodeSetter::set_scene_node(
    Scene& scene,
    const DanglingBaseClassRef<SceneNode>& node,
    VariableAndHash<std::string> node_name,
    SourceLocation loc)
{
    removal_tokens_.set(node->on_clear.early, loc);
    removal_tokens_.add([this, node](){
        keep_offset_.notify_destroyed(node.get());
    }, loc);
}
