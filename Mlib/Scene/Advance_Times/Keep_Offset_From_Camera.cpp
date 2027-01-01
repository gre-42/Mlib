#include "Keep_Offset_From_Camera.hpp"
#include <Mlib/Math/Fixed_Rodrigues.hpp>
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Memory/Object_Pool.hpp>
#include <Mlib/OpenGL/Selected_Cameras/Selected_Cameras.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Time.hpp>

using namespace Mlib;

KeepOffsetFromCamera::KeepOffsetFromCamera(
    SelectedCameras& cameras,
    const FixedArray<float, 3>& offset,
    const FixedArray<float, 3>& grid,
    const DanglingBaseClassRef<SceneNode>& follower_node)
    : on_destroy_follower_node_{ nullptr, CURRENT_SOURCE_LOCATION }
    , cameras_{ cameras }
    , offset_{ offset }
    , grid_{ grid }
    , follower_node_{ follower_node.ptr() }
    , transformation_matrix_{ fixed_nans<float, 3, 3>(), fixed_nans<ScenePos, 3>() }
    , camera_changed_deletion_token_{
        cameras.camera_changed,
        [this]() {
            if (follower_node_ == nullptr) {
                return;
            }
            set_absolute_model_matrix(follower_node_->absolute_model_matrix(), CURRENT_SOURCE_LOCATION);
            advance_time(NAN);
            auto trafo = get_new_absolute_model_matrix();
            follower_node_->set_absolute_pose(
                trafo.t,
                matrix_2_tait_bryan_angles(trafo.R),
                1.f,
                SceneTime::initial());
            }
    }
{}

KeepOffsetFromCamera::~KeepOffsetFromCamera() {
    on_destroy.clear();
    camera_changed_deletion_token_.reset();
}

void KeepOffsetFromCamera::advance_time(float dt, const StaticWorld& world) {
    advance_time(dt);
}

void KeepOffsetFromCamera::advance_time(float dt) {
    if (is_deactivated(0)) {
        return;
    }
    auto new_position_abs = cameras_.camera(CURRENT_SOURCE_LOCATION).node->absolute_model_matrix().t + offset_.casted<ScenePos>();
    if (all(grid_ == 0.f)) {
        transformation_matrix_.t = new_position_abs;
    } else {
        auto R = transformation_matrix_.R.casted<ScenePos>();
        auto diff_rel = dot(new_position_abs, R);
        for (size_t i = 0; i < 3; ++i) {
            if (grid_(i) == 0.f) {
                diff_rel(i) = 0.;
            } else {
                diff_rel(i) = std::remainder(diff_rel(i), (ScenePos)grid_(i));
            }
        }
        transformation_matrix_.t = new_position_abs - dot1d(R, diff_rel);
    }
}

void KeepOffsetFromCamera::set_absolute_model_matrix(
    const TransformationMatrix<float, ScenePos, 3>& absolute_model_matrix,
    const SourceLocation& loc)
{
    transformation_matrix_ = absolute_model_matrix;
}

TransformationMatrix<float, ScenePos, 3> KeepOffsetFromCamera::get_new_absolute_model_matrix() const {
    return transformation_matrix_;
}

bool KeepOffsetFromCamera::is_deactivated(uint32_t rec) const {
    if (rec > 100) {
        throw std::runtime_error("KeepOffsetFromCamera::is_deactivated recursion depth exceeded");
    }
    auto cam = cameras_.try_camera(CURRENT_SOURCE_LOCATION);
    if (!cam.has_value()) {
        return true;
    }
    return cam->node->is_deactivated(rec + 1);
}

void KeepOffsetFromCamera::set_scene_node(
    Scene& scene,
    const DanglingBaseClassRef<SceneNode>& node,
    VariableAndHash<std::string> node_name,
    SourceLocation loc)
{
    on_destroy_follower_node_.set(node->on_clear.early, loc);
    on_destroy_follower_node_.add([this, node](){
        if (node->has_absolute_movable()) {
            if (&node->get_absolute_movable(CURRENT_SOURCE_LOCATION).get() != this) {
                verbose_abort("Unexpected absolute movable");
            }
            node->clear_absolute_movable();
        }
        follower_node_ = nullptr;
        global_object_pool.remove(this);
    }, loc);
    node->set_absolute_movable({ *this, CURRENT_SOURCE_LOCATION });
}
