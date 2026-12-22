#pragma once
#include <Mlib/Geometry/Primitives/Axis_Aligned_Bounding_Box.hpp>
#include <Mlib/Misc/FPath.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Style.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <cstdint>
#include <vector>

namespace Mlib {

enum class TerrainType: uint32_t;
struct OsmResourceConfig;

struct OsmGenerateInsertsMap {
    FPath osm;
    OsmStyle style;
};

struct OsmGenerateInserts {
    AxisAlignedBoundingBox<CompressedScenePos, 2> domain = uninitialized;
    FixedArray<CompressedScenePos, 2> cell_size = uninitialized;
    FixedArray<CompressedScenePos, 2> translation_noise = uninitialized;
    std::vector<SceneDir> rotations;
    std::vector<OsmGenerateInsertsMap> maps;
};

void from_json(const nlohmann::json& j, OsmGenerateInserts& inserts);
void from_json(const nlohmann::json& j, OsmGenerateInsertsMap& map);

void osm_generate_inserts(
    OsmResourceConfig& config,
    const std::vector<OsmGenerateInserts>& generate_inserts);

}
