#pragma once
#include <Mlib/Array/Array_Forward.hpp>
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <cstdint>

namespace Mlib {

template <class TDir, class TPos, size_t n>
class TransformationMatrix;

class IAbsoluteMovable: public virtual DanglingBaseClass {
public:
    virtual ~IAbsoluteMovable() = default;
    virtual void set_absolute_model_matrix(
        const TransformationMatrix<float, ScenePos, 3>& absolute_model_matrix,
        const SourceLocation& loc) = 0;
    virtual TransformationMatrix<float, ScenePos, 3> get_new_absolute_model_matrix() const = 0;
    virtual bool is_deactivated(uint32_t rec) const = 0;
};

}
