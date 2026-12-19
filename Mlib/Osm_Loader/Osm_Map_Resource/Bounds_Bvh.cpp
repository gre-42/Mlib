#include "Bounds_Bvh.hpp"
#include <Mlib/Scene_Config/Bvh_Config.hpp>

using namespace Mlib;

BoundsBvh::BoundsBvh()
    : bvh_{ {100., 100.}, BVH_LEVELS_100 }
{}

BoundsBvh::~BoundsBvh() = default;

void BoundsBvh::insert(
    const TransformationMatrix<double, double, 2>& trafo,
    const AxisAlignedBoundingBox<double, 2>& aabb,
    double margin)
{
    auto kernel = AxisAlignedBoundingBox<double, 2>::from_center_and_radius(fixed_zeros<double, 2>(), margin);
    auto padded_aabb = aabb + kernel;
    auto taabb = TransformedAabb<double, double, 2>::from_model(trafo, padded_aabb);
    bvh_.insert(padded_aabb.transformed(trafo), taabb);
}

bool BoundsBvh::contains(const FixedArray<CompressedScenePos, 2>& p) const {
    auto up = funpack(p);
    return !bvh_.visit(up, [&](const auto& d){
        return !d.contains(up);
    });
}
