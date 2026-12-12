#include "Nodes_And_Ways.hpp"
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Elements.hpp>

using namespace Mlib;

void NodesAndWays::merge(NodesAndWays& source) {
    nodes.merge(source.nodes);
    ways.merge(source.ways);
    relations.merge(source.relations);
    if (!source.nodes.empty()) {
        throw std::runtime_error("Detected duplicate nodes");
    }
    if (!source.ways.empty()) {
        throw std::runtime_error("Detected duplicate ways");
    }
    if (!source.relations.empty()) {
        throw std::runtime_error("Detected duplicate relations");
    }
}
