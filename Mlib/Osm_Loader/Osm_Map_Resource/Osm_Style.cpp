#include "Osm_Style.hpp"
#include <Mlib/Json/Json_View.hpp>
#include <Mlib/Misc/Argument_List.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Triangle_Sampler/Terrain_Type.hpp>

using namespace Mlib;

namespace KnownArgs {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(default_terrain_type);
}

void Mlib::from_json(const nlohmann::json& j, OsmStyle& osm_style) {
    JsonView jv{j};
    jv.validate(KnownArgs::options);
    osm_style.default_terrain_type = jv.at<TerrainType>(KnownArgs::default_terrain_type);
}
