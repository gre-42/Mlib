#include "Bounds_Bvh.hpp"
#include <Mlib/Geometry/Exceptions/Point_Exception.hpp>
#include <Mlib/Scene_Config/Bvh_Config.hpp>

using namespace Mlib;

BoundsBvh::BoundsBvh(
    double small_margin,
    double large_margin)
    : small_margin_{ small_margin }
    , large_margin_{ large_margin }
    , bvh_{ {100., 100.}, BVH_LEVELS_100 }
    , current_style_id_{ 0 }
{}

BoundsBvh::~BoundsBvh() = default;

void BoundsBvh::insert(
    const TransformationMatrix<double, double, 2>& trafo,
    const AxisAlignedBoundingBox<double, 2>& aabb,
    const OsmStyle& style)
{
    auto taabb = TransformedAabb<double, double, 2>::from_model(trafo, aabb);
    bvh_.insert(aabb.transformed(trafo), BoundedStyle{current_style_id_++, style, taabb});
}

bool BoundsBvh::contains_small_margin(const FixedArray<CompressedScenePos, 2>& p) const {
    return get(p, small_margin_) != nullptr;
}

bool BoundsBvh::contains_large_margin(const FixedArray<CompressedScenePos, 2>& p) const {
    return get(p, large_margin_) != nullptr;
}

const OsmStyle& BoundsBvh::get_small_margin(const FixedArray<CompressedScenePos, 2>& p) const {
    auto res = get(p, small_margin_);
    if (res == nullptr) {
        throw PointException(p, "Could not get small margin");
    }
    return *res;
}

const OsmStyle* BoundsBvh::get(const FixedArray<CompressedScenePos, 2>& p, double margin) const {
    const BoundedStyle* result = nullptr;
    auto up = funpack(p);
    auto outer_aabb = AxisAlignedBoundingBox<double, 2>::from_center_and_radius(up, margin);
    bvh_.visit(outer_aabb, [&](const auto& bounds){
        auto inner_aabb = AxisAlignedBoundingBox<double, 2>::from_center_and_radius(
            bounds.taabb.itrafo.transform(up), margin);
        if (inner_aabb.intersects(bounds.taabb.inner_aabb)) {
            if ((result == nullptr) || (bounds.id < result->id)) {
                result = &bounds;
            }
        }
        return true;
    });
    return (result == nullptr)
        ? nullptr
        : &result->style;
}

void BoundsBvh::print(std::ostream& ostr, const BvhPrintingOptions& opts, size_t rec) const {
    bvh_.print(ostr, opts, rec);
}

std::ostream& Mlib::operator << (std::ostream& ostr, const BoundsBvh& bounds_bvh) {
    bounds_bvh.print(ostr, BvhPrintingOptions{});
    return ostr;
}
