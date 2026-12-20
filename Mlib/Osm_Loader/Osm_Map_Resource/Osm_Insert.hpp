#pragma once
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <Mlib/Misc/FPath.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Style.hpp>
#include <nlohmann/json_fwd.hpp>

namespace Mlib {

struct OsmInsert {
    FPath osm;
    OsmStyle style;
    TransformationMatrix<double, double, 2> transform = uninitialized;
};

void from_json(const nlohmann::json& j, OsmInsert& osm_insert);

}
