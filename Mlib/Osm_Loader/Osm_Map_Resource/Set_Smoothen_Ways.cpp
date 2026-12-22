#include "Set_Smoothen_Ways.hpp"
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Elements.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Nodes_And_Ways.hpp>

using namespace Mlib;

void Mlib::set_smoothen_ways(NodesAndWays& naws, bool smoothen_ways) {
    for (auto& [_, w] : naws.ways) {
        if (!w.tags.contains("smoothen")) {
            w.tags["smoothen"] = smoothen_ways ? "yes" : "no";
        }
    }
}
