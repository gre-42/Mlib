#include "Street_Bvh_3d.hpp"
#include <Mlib/Scene_Config/Bvh_Config.hpp>

using namespace Mlib;

StreetBvh3d::StreetBvh3d()
    : bvh{ {(CompressedScenePos)100.f, (CompressedScenePos)100.f, (CompressedScenePos)100.f}, BVH_LEVELS_100 }
{}

StreetBvh3d::~StreetBvh3d() = default;
