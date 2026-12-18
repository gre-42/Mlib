#include "Bounds_Bvh.hpp"
#include <Mlib/Scene_Config/Bvh_Config.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>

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
    auto taabb = TransformedAabb<double, double, 2>::from_model(trafo, aabb + kernel);
    bvh_.insert(aabb.transformed(trafo), taabb);
}
