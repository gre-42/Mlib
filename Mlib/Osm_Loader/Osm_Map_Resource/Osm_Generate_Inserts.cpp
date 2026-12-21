#include "Osm_Generate_Inserts.hpp"
#include <Mlib/Geometry/Primitives/Axis_Aligned_Bounding_Box_Json.hpp>
#include <Mlib/Json/Json_View.hpp>
#include <Mlib/Math/Fixed_Rotation_2D.hpp>
#include <Mlib/Misc/Argument_List.hpp>
#include <Mlib/Misc/FPath_Json.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Resource_Config.hpp>
#include <Mlib/Stats/Fast_Random_Number_Generators.hpp>

using namespace Mlib;

namespace OsmGenerateInsertsMapArgs {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(osm);
DECLARE_ARGUMENT(style);
}

void Mlib::from_json(const nlohmann::json& j, OsmGenerateInsertsMap& map) {
    JsonView jv{j};
    jv.validate(OsmGenerateInsertsMapArgs::options);
    map.osm = jv.at<FPath>(OsmGenerateInsertsMapArgs::osm);
    map.style = jv.at<OsmStyle>(OsmGenerateInsertsMapArgs::style);
}

namespace OsmGenerateInsertsArgs {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(domain);
DECLARE_ARGUMENT(cell_size);
DECLARE_ARGUMENT(translation_noise);
DECLARE_ARGUMENT(rotations);
DECLARE_ARGUMENT(maps);
}

void Mlib::from_json(const nlohmann::json& j, OsmGenerateInserts& inserts) {
    JsonView jv{j};
    jv.validate(OsmGenerateInsertsArgs::options);
    inserts.domain = jv.at<DefaultUninitialized<AxisAlignedBoundingBox<CompressedScenePos, 2>>>(OsmGenerateInsertsArgs::domain);
    inserts.cell_size = jv.at<EFixedArray<CompressedScenePos, 2>>(OsmGenerateInsertsArgs::cell_size);
    inserts.translation_noise = jv.at<EFixedArray<CompressedScenePos, 2>>(OsmGenerateInsertsArgs::translation_noise);
    inserts.rotations = jv.at<std::vector<SceneDir>>(OsmGenerateInsertsArgs::rotations);
    inserts.maps = jv.at<std::vector<OsmGenerateInsertsMap>>(OsmGenerateInsertsArgs::maps);
}

void Mlib::osm_generate_inserts(
    OsmResourceConfig& config,
    const OsmGenerateInserts& generate_inserts)
{
    if (generate_inserts.maps.empty()) {
        return;
    }
    if (generate_inserts.rotations.empty()) {
        throw std::runtime_error("No OSM rotations given");
    }
    if (any(generate_inserts.cell_size <= (CompressedScenePos)0.f)) {
        throw std::runtime_error("Cell size must be positive");
    }
    std::list<OsmInsert> inserts;
    FastUniformIntRandomNumberGenerator<size_t> yangle_rng{1282, 0, generate_inserts.rotations.size() - 1};
    FastUniformRandomNumberGenerator<double> x_rng{1743, -(double)generate_inserts.translation_noise(0), (double)generate_inserts.translation_noise(0)};
    FastUniformRandomNumberGenerator<double> y_rng{1343, -(double)generate_inserts.translation_noise(1), (double)generate_inserts.translation_noise(1)};
    FastUniformIntRandomNumberGenerator<uint32_t> map_rng{9375, 0, integral_cast<uint32_t>(generate_inserts.maps.size() - 1)};
    for (CompressedScenePos x = generate_inserts.domain.min(0); x < generate_inserts.domain.max(0); x += generate_inserts.cell_size(0)) {
        for (CompressedScenePos y = generate_inserts.domain.min(1); y < generate_inserts.domain.max(1); y += generate_inserts.cell_size(1)) {
            auto map_id = map_rng();
            const auto& map = generate_inserts.maps.at(map_id);
            auto yangle = generate_inserts.rotations[yangle_rng()] * (double)degrees;
            auto R = fixed_rotation_2d(yangle);
            auto trafo = TransformationMatrix<double, double, 2>{R, FixedArray<double, 2>{funpack(x) + x_rng(), funpack(y) + y_rng()}};
            inserts.emplace_back(map.osm, map.style, trafo);
        }
    }
    config.insert.insert(config.insert.end(), inserts.begin(), inserts.end());
}
