#pragma once
#include <Mlib/Map/Map.hpp>
#include <cstdint>
#include <set>
#include <string>

namespace Mlib {

enum class RoadType: uint32_t;

RoadType get_road_type(
    const std::string& way_id,
    const Map<std::string, std::string>& tags,
    const std::set<std::string>& path_tags);

}
