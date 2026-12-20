#pragma once
#include <Mlib/Geometry/Primitives/Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Insert.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <iosfwd>
#include <iterator>
#include <list>
#include <ranges>

namespace Mlib {

template <typename TData, size_t... tshape>
class FixedArray;

struct BoundedStyle {
    size_t id;
    OsmStyle style;
    TransformedAabb<double, double, 2> taabb;
};

class BoundsBvh {
public:
    explicit BoundsBvh(
        double small_margin,
        double large_margin);
    ~BoundsBvh();
    void insert(
        const TransformationMatrix<double, double, 2>& trafo,
        const AxisAlignedBoundingBox<double, 2>& aabb,
        const OsmStyle& style);
    bool contains_small_margin(const FixedArray<CompressedScenePos, 2>& p) const;
    bool contains_large_margin(const FixedArray<CompressedScenePos, 2>& p) const;
    const OsmStyle& get_small_margin(const FixedArray<CompressedScenePos, 2>& p) const;
    template <std::forward_iterator TBegin, std::sentinel_for<TBegin> TEnd>
    bool maybe_intersects_large_margin(const TBegin& begin, const TEnd& end) const {
        auto outer_aabb = AxisAlignedBoundingBox<double, 2>::from_iterator(begin, end);
        outer_aabb.enlarge_by_radius(large_margin_);
        return !bvh_.visit(outer_aabb, [&](const auto& bounds){
            auto m = [&bounds](const auto& v){
                return bounds.taabb.itrafo.transform(funpack(v));
            };
            auto mits = std::ranges::subrange(begin, end) | std::views::transform(m);
            auto inner_aabb = AxisAlignedBoundingBox<double, 2>::from_iterator(mits.begin(), mits.end());
            inner_aabb.enlarge_by_radius(large_margin_);
            return !inner_aabb.intersects(bounds.taabb.inner_aabb);
        });
    }
    void print(std::ostream& ostr, const BvhPrintingOptions& opts, size_t rec = 0) const;
private:
    const OsmStyle* get(const FixedArray<CompressedScenePos, 2>& p, double margin) const;
    double small_margin_;
    double large_margin_;
    Bvh<double, 2, BoundedStyle> bvh_;
    size_t current_style_id_;
};

std::ostream& operator << (std::ostream& ostr, const BoundsBvh& bounds_bvh);

}
