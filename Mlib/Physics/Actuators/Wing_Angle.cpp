#include "Wing_Angle.hpp"
#include <Mlib/Math/Fixed_Rodrigues.hpp>
#include <Mlib/Math/Transformation/Rotation_Matrix.hpp>
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>

using namespace Mlib;

WingAngle::WingAngle(DanglingBaseClassPtr<SceneNode> node, SceneDir& angle)
    : node_{ node }
    , angle_{ angle }
    , location_{ fixed_nans<SceneDir, 3, 3>(), fixed_nans<ScenePos, 3>() }
{
    if (node != nullptr) {
        node->set_relative_movable({ *this, CURRENT_SOURCE_LOCATION });
    }
}

WingAngle::~WingAngle() {
    if (node_ != nullptr) {
        node_->clearing_observers.remove(
            { *this, CURRENT_SOURCE_LOCATION },
            ObserverDoesNotExistBehavior::IGNORE);
        if (node_->has_relative_movable()) {
            if (&node_->get_relative_movable(CURRENT_SOURCE_LOCATION).get() != this) {
                verbose_abort("Unexpected relative movable");
            }
            node_->clear_relative_movable();
        }
    }
}

void WingAngle::notify_destroyed(SceneNode& destroyed_object) {
    if (destroyed_object.has_relative_movable()) {
        if (&destroyed_object.get_relative_movable(CURRENT_SOURCE_LOCATION).get() != this) {
            verbose_abort("Unexpected relative movable");
        }
        destroyed_object.clear_relative_movable();
    }
    node_ = nullptr;
}

void WingAngle::set_initial_relative_model_matrix(const TransformationMatrix<SceneDir, ScenePos, 3>& relative_model_matrix) {
    location_ = relative_model_matrix;
}

void WingAngle::set_updated_relative_model_matrix(const TransformationMatrix<SceneDir, ScenePos, 3>& relative_model_matrix) {
    // Do nothing
}

void WingAngle::set_absolute_model_matrix(const TransformationMatrix<SceneDir, ScenePos, 3>& absolute_model_matrix) {
    // Do nothing
}

TransformationMatrix<SceneDir, ScenePos, 3> WingAngle::get_new_relative_model_matrix() const {
    auto R = RotationMatrix{rodrigues2(FixedArray<SceneDir, 3>{1.f, 0.f, 0.f}, angle_)};
    return location_ * R;
}
