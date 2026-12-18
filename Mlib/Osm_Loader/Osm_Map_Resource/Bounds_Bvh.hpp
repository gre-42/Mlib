#pragma once
#include <Mlib/Geometry/Primitives/Bvh.hpp>
#include <Mlib/Iterator/Mapped_Iterator.hpp>
#include <list>

namespace Mlib {

class BoundsBvh {
public:
    explicit BoundsBvh();
    ~BoundsBvh();
    void insert(
        const TransformationMatrix<double, double, 2>& trafo,
        const AxisAlignedBoundingBox<double, 2>& aabb,
        double margin);
    template <class TBegin, class TEnd>
    bool maybe_intersects(const TBegin& begin, const TEnd& end) const {
        auto outer_aabb = AxisAlignedBoundingBox<double, 2>::from_iterator(begin, end);
        return !bvh_.visit(outer_aabb, [&](const auto& bounds){
            auto mit = [&bounds](const auto& it){
                return MappedIterator{it, [&bounds](const auto& v){
                    return bounds.itrafo.transform(funpack(v));
                }};
            };
            auto inner_aabb = AxisAlignedBoundingBox<double, 2>::from_iterator(mit(begin), mit(end));
            return !inner_aabb.intersects(bounds.inner_aabb);
        });
    }
private:
    Bvh<double, 2, TransformedAabb<double, double, 2>> bvh_;
};

}
