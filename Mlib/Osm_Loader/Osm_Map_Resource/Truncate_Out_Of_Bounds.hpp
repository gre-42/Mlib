#pragma once
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <cstddef>

namespace Mlib {

struct NodesAndWays;
template <class TData, size_t tndim>
class AxisAlignedBoundingBox;
class BoundsBvh;

void truncate_geo_out_of_bounds(
    NodesAndWays& naws,
    const AxisAlignedBoundingBox<double, 2>& aabb);

void truncate_meters_out_of_bounds(
    NodesAndWays& naws,
    const AxisAlignedBoundingBox<CompressedScenePos, 2>& aabb);

void truncate_meters_out_of_bounds(
    NodesAndWays& naws,
    const BoundsBvh& bounds_bvh);

}
