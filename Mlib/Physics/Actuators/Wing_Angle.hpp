#pragma once
#include <Mlib/Array/Fixed_Array.hpp>
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <Mlib/Scene_Graph/Interfaces/Scene_Node/IRelative_Movable.hpp>

namespace Mlib {

class WingAngle final: public DestructionObserver<SceneNode&>, public IRelativeMovable, public virtual DanglingBaseClass {
public:
    explicit WingAngle(DanglingBaseClassPtr<SceneNode> node, SceneDir& angle);
    virtual ~WingAngle() override;

    // DestructionObserver
    virtual void notify_destroyed(SceneNode& destroyed_object) override;

    // IRelativeMovable
    virtual void set_initial_relative_model_matrix(const TransformationMatrix<SceneDir, ScenePos, 3>& relative_model_matrix) override;
    virtual void set_updated_relative_model_matrix(const TransformationMatrix<SceneDir, ScenePos, 3>& relative_model_matrix) override;
    virtual void set_absolute_model_matrix(const TransformationMatrix<SceneDir, ScenePos, 3>& absolute_model_matrix) override;
    virtual TransformationMatrix<SceneDir, ScenePos, 3> get_new_relative_model_matrix() const override;
private:
    DanglingBaseClassPtr<SceneNode> node_;
    SceneDir& angle_;
    TransformationMatrix<SceneDir, ScenePos, 3> location_;
};

}
