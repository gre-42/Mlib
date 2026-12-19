#include "Nodes_And_Ways.hpp"
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Elements.hpp>

using namespace Mlib;

void NodesAndWays::merge(NodesAndWays& source) {
    nodes.merge(source.nodes);
    ways.merge(source.ways);
    relations.merge(source.relations);
    if (!source.nodes.empty()) {
        for (const auto& [i, _] : source.nodes) {
            lerr() << "Duplicate node ID: " << i;
        }
        throw std::runtime_error("Detected duplicate node IDs during merge");
    }
    if (!source.ways.empty()) {
        for (const auto& [i, _] : source.ways) {
            lerr() << "Duplicate way ID: " << i;
        }
        throw std::runtime_error("Detected duplicate way IDs during merge");
    }
    if (!source.relations.empty()) {
        for (const auto& [i, _] : source.relations) {
            lerr() << "Duplicate relation ID: " << i;
        }
        throw std::runtime_error("Detected duplicate relation IDs during merge");
    }
}
