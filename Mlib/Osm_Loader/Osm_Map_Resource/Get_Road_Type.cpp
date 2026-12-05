#include "Get_Road_Type.hpp"
#include <Mlib/Osm_Loader/Osm_Map_Resource/Road_Type.hpp>

using namespace Mlib;

RoadType Mlib::get_road_type(
    const std::string& way_id,
    const Map<std::string, std::string>& tags,
    const std::set<std::string>& path_tags)
{
    RoadType road_type = RoadType::STREET;
    if (tags.contains("highway")) {
        if (path_tags.contains(tags.at("highway")) ||
            ((tags.find("lanes") != tags.end()) && tags.at("lanes") == "1"))
        {
            road_type = RoadType::PATH;
        }
        if (tags.at("highway") == "wall")
        {
            road_type = RoadType::WALL;
        }
    } else if (tags.contains("aeroway")) {
        if (tags.contains("runway", "displaced_threshold")) {
            if (!tags.contains("aeroway", "runway")) {
                throw std::runtime_error("Way \"" + way_id + "\" is no runway but contains an aeroway=runway tag");
            }
            road_type = RoadType::RUNWAY_DISPLACED_THRESHOLD;
        } else if (tags.contains("aeroway", "runway")) {
            road_type = RoadType::RUNWAY;
        } else if (tags.contains("aeroway", "taxilane")) {
            road_type = RoadType::TAXILANE;
        } else if (tags.contains("aeroway", "taxiway")) {
            road_type = RoadType::TAXIWAY;
        } else if (tags.contains("aeroway", "parking_position")) {
            road_type = RoadType::AEROWAY_PARKING_POSITION;
        } else {
            throw std::runtime_error(std::format("Unknown aeroway: \"{}\"", tags.at("aeroway")));
        }
    } else {
        throw std::runtime_error("Unknown way type");
    }
    return road_type;
}
