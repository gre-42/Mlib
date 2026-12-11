#include "Osm_Insert.hpp"
#include <Mlib/Json/Json_View.hpp>
#include <Mlib/Math/Transformation/Transformation_Matrix_Json.hpp>
#include <Mlib/Misc/Argument_List.hpp>
#include <Mlib/Misc/FPath_Json.hpp>

using namespace Mlib;

namespace KnownArgs {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(prefix);
DECLARE_ARGUMENT(osm);
DECLARE_ARGUMENT(transform);
}

void Mlib::from_json(const nlohmann::json& j, OsmInsert& osm_insert) {
    JsonView jv{j};
    jv.validate(KnownArgs::options);
    osm_insert.prefix = jv.at<std::string>(KnownArgs::prefix);
    osm_insert.osm = jv.at<FPath>(KnownArgs::osm);
    osm_insert.transform = transformation_matrix_from_json<double, double, 2>(jv.at(KnownArgs::transform));
}
