#pragma once
#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <optional>

namespace Mlib {

enum class TerrainType: uint32_t;

struct OsmStyle {
    std::optional<bool> smoothen_ways;
    TerrainType default_terrain_type;
};

void from_json(const nlohmann::json& j, OsmStyle& osm_style);

}
