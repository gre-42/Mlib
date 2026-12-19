#pragma once
#include <Mlib/Geometry/Primitives/Bvh.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <iterator>
#include <list>
#include <ranges>

namespace Mlib {

template <typename TData, size_t... tshape>
class FixedArray;

class BoundsBvh {
public:
    explicit BoundsBvh();
    ~BoundsBvh();
    void insert(
        const TransformationMatrix<double, double, 2>& trafo,
        const AxisAlignedBoundingBox<double, 2>& aabb,
        double margin);
    bool contains(const FixedArray<CompressedScenePos, 2>& p) const;
    template <std::forward_iterator TBegin, std::sentinel_for<TBegin> TEnd>
    bool maybe_intersects(const TBegin& begin, const TEnd& end) const {
        auto outer_aabb = AxisAlignedBoundingBox<double, 2>::from_iterator(begin, end);
        return !bvh_.visit(outer_aabb, [&](const auto& bounds){
            auto m = [&bounds](const auto& v){
                return bounds.itrafo.transform(funpack(v));
            };
            auto mits = std::ranges::subrange(begin, end) | std::views::transform(m);
            auto inner_aabb = AxisAlignedBoundingBox<double, 2>::from_iterator(mits.begin(), mits.end());
            return !inner_aabb.intersects(bounds.inner_aabb);
        });
    }
private:
    Bvh<double, 2, TransformedAabb<double, double, 2>> bvh_;
};

}
