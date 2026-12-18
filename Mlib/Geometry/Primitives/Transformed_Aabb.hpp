#pragma once
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <Mlib/Math/Transformation/Translation_Matrix.hpp>
#include <Mlib/Misc/Pragma_Gcc.hpp>
#include <iosfwd>

PRAGMA_GCC_O3_BEGIN

namespace Mlib {

template <class TInner, class TOuter, size_t tndim>
class TransformedAabb {
public:
    TransformedAabb(Uninitialized)
        : inner_aabb{ uninitialized }
    {}
    static TransformedAabb from_model(
        const TransformationMatrix<TInner, TOuter, tndim>& transformation,
        const AxisAlignedBoundingBox<TInner, tndim>& inner_aabb)
    {
        return TransformedAabb{transformation.template casted<TOuter, TOuter>().inverted(), inner_aabb};
    }
    bool contains(const FixedArray<TOuter, tndim>& point) const {
        return inner_aabb.contains(itrafo.transform(point).template casted<TInner>());
    }
    TransformedAabb<TInner, TOuter, tndim> transformed(
        const TransformationMatrix<TInner, TOuter, 3>& transformation_matrix) const
    {
        return {itrafo * transformation_matrix.template casted<TOuter, TOuter>.inverted(), inner_aabb};
    }
    AxisAlignedBoundingBox<TOuter, tndim> outer_aabb() const {
        return inner_aabb.template casted<TOuter>().transformed(itrafo.inverted());
    }
    template <class TInner2, class TOuter2>
    TransformedAabb<TInner2, TOuter2, tndim> casted() const {
        return {
            itrafo.template casted<TOuter2, TOuter2, tndim>(),
            inner_aabb.template casted<TInner2>()
        };
    }
    bool operator == (const TransformedAabb& other) const {
        return (itrafo == other.itrafo) &&
               (inner_aabb == other.inner_aabb);
    }
    void print(std::ostream& ostr, size_t rec = 0) const {
        std::string indent(rec, ' ');
        ostr << indent << "itrafo " << itrafo << "inner aabb " << inner_aabb;
    }
    TransformationMatrix<TOuter, TOuter, tndim> itrafo;
    AxisAlignedBoundingBox<TInner, tndim> inner_aabb;
private:
    TransformedAabb(
        const TransformationMatrix<TOuter, TOuter, tndim>& itrafo,
        const AxisAlignedBoundingBox<TInner, tndim>& inner_aabb)
        : itrafo{ itrafo }
        , inner_aabb{ inner_aabb }
    {}
};

template <class TInner, class TOuter, size_t tndim>
TransformedAabb<TInner, TOuter, tndim> operator + (
    const TransformedAabb<TInner, TOuter, tndim>& taabb,
    const FixedArray<TOuter, 3>& x)
{
    return {
        taabb.itrafo * TranslationMatrix{x}.inverted(),
        taabb.inner_aabb
    };
}

template <class TInner, class TOuter, size_t tndim>
TransformedAabb<TInner, TOuter, tndim> operator - (
    const TransformedAabb<TInner, TOuter, tndim>& taabb,
    const FixedArray<TOuter, 3>& x)
{
    return taabb + (-x);
}

template <class TInner, class TOuter, size_t tndim>
inline bool intersects(const TransformedAabb<TInner, TOuter, tndim>& b, const FixedArray<TOuter, tndim>& a) {
    return b.contains(a);
}

template <class TInner, class TOuter, size_t tndim>
inline bool intersects(const FixedArray<TOuter, tndim>& a, const TransformedAabb<TInner, TOuter, tndim>& b) {
    return b.contains(a);
}

template <class TInner, class TOuter, size_t tndim>
void print(const TransformedAabb<TInner, TOuter, tndim>& taabb, std::ostream& ostr, size_t rec = 0) {
    taabb.print(ostr, rec);
}

}

PRAGMA_GCC_O3_END
