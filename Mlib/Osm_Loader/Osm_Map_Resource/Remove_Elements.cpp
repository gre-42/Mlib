#include "Remove_Elements.hpp"
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Elements.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Nodes_And_Ways.hpp>

using namespace Mlib;

void Mlib::remove_bridges(NodesAndWays& naws) {
    std::erase_if(
        naws.ways,
        [](const auto& way){
            return (way.tags.contains("highway") || way.tags.contains("aeroway")) &&
                    safe_stoi(way.tags.get("layer", "0")) > 0;
        });
}

void Mlib::remove_tunnels(NodesAndWays& naws) {
    std::erase_if(
        naws.ways,
        [](const auto& way){
            return (way.tags.contains("highway") || way.tags.contains("aeroway")) &&
                    safe_stoi(way.tags.get("layer", "0")) < 0;
        });
}

void Mlib::remove_map_outer_contour(NodesAndWays& naws) {
    std::erase_if(
        naws.ways,
        [](const auto& way){ return way.second.tags.contains("name", "map-outer-contour"); });
}
