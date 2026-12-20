#pragma once
#include <Mlib/Array/Fixed_Array.hpp>
#include <Mlib/Scene_Config/Bvh_Config.hpp>
#include <map>
#include <optional>
#include <string>

namespace Mlib {

template <class TDir, class TPos, size_t n>
class TransformationMatrix;

struct GeoNode;
struct Way;
struct Relation;

enum class NodeOutOfBoundsBehavior {
    IGNORE,
    THROW
};

enum class LayerRole {
    GLOBAL,
    REGION
};

class OsmBounds;

void parse_osm_xml(
    const std::string& filename,
    OsmBounds& bounds,
    std::map<std::string, GeoNode>& geo_nodes,
    std::map<std::string, Way>& ways,
    std::map<std::string, Relation>& relations,
    NodeOutOfBoundsBehavior node_out_of_bounds_behavior,
    LayerRole layer_role,
    const std::string& layer_prefix);

}
