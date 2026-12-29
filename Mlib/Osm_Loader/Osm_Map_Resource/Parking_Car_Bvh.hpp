#pragma once
#include <Mlib/Geometry/Primitives/Bvh.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <list>

namespace Mlib {

struct Node;
enum class WayNotFoundBehavior;

class ParkingCarBvh {
public:
    using Position2d = FixedArray<CompressedScenePos, 2>;
    ParkingCarBvh();
    ~ParkingCarBvh();
    void add(const Position2d& position, CompressedScenePos radius);
    bool has_neighbor(
        const Position2d& position,
        CompressedScenePos max_dist) const;
private:
    Bvh<CompressedScenePos, 2, Position2d> bvh_;
};

}
