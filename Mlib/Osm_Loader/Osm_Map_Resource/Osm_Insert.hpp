#pragma once
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <Mlib/Misc/FPath.hpp>
#include <nlohmann/json_fwd.hpp>

namespace Mlib {

struct OsmInsert {
    std::string prefix;
    FPath osm;
    TransformationMatrix<double, double, 2> transform = uninitialized;
};

void from_json(const nlohmann::json& j, OsmInsert& osm_insert);

}
