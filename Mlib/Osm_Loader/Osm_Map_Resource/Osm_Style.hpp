#pragma once
#include <cstdint>
#include <nlohmann/json_fwd.hpp>

namespace Mlib {

enum class TerrainType: uint32_t;

struct OsmStyle {
    TerrainType default_terrain_type;
};

void from_json(const nlohmann::json& j, OsmStyle& osm_style);

}
