#include "Parking_Car_Bvh.hpp"
#include <Mlib/Scene_Config/Bvh_Config.hpp>
#include <stdexcept>

using namespace Mlib;

ParkingCarBvh::ParkingCarBvh()
    : bvh_{{(CompressedScenePos)10.f, (CompressedScenePos)10.f}, BVH_LEVELS_10}
{}

ParkingCarBvh::~ParkingCarBvh() = default;

void ParkingCarBvh::add(const Position2d& position, CompressedScenePos radius) {
    bvh_.insert(AxisAlignedBoundingBox<CompressedScenePos, 2>::from_center_and_radius(position, radius), position);
}

bool ParkingCarBvh::has_neighbor(
    const Position2d& position,
    CompressedScenePos max_dist) const
{
    return bvh_.has_neighbor2(position, max_dist, [&position](const Position2d& other) {
        return sum(squared(other - position));
    });
}
