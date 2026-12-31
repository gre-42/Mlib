#include "Classify.hpp"
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Elements.hpp>

using namespace Mlib;

bool Mlib::is_street_like(const Way& way) {
    return way.tags.contains("highway") ||
           way.tags.contains("aeroway") ||
           way.tags.contains("railway") ||
           way.tags.contains("tunnel") ||
           way.tags.contains("man_made", "bridge");
}

bool Mlib::is_not_street_like(const Way& way) {
    return way.tags.contains("building") ||
           way.tags.contains("indoor", "area") ||
           way.tags.contains("area") ||
           way.tags.contains("amenity", "parking") ||
           way.tags.contains("boundary") ||
           way.tags.contains("leisure") ||
           way.tags.contains("barrier") ||
           way.tags.contains("man_made", "pipeline");
}
