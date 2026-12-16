#pragma once
#include <Mlib/Geometry/Primitives/Bounding_Sphere.hpp>
#include <Mlib/Misc/FPath.hpp>
#include <nlohmann/json_fwd.hpp>
#include <string>

namespace Mlib {

enum class TerrainType: uint32_t;

struct OsmStyle {
    BoundingSphere<CompressedScenePos, 2> bounding_sphere = uninitialized;
    TerrainType default_terrain_type;
};

void from_json(const nlohmann::json& j, OsmStyle& osm_style);

}
