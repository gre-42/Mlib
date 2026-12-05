#pragma once
#include <map>
#include <string>

namespace Mlib {

class ResourceNameCycle;
class BatchResourceInstantiator;
class StreetBvh2d;
class GroundBvh;
struct Node;

enum class InstanceModifiers {
    NONE = 0,
    RANDOM_YANGLE = 1 << 0,
    RANDOM_SCALE = 1 << 1
};

inline bool any(InstanceModifiers m) {
    return m != InstanceModifiers::NONE;
}

inline InstanceModifiers operator | (InstanceModifiers a, InstanceModifiers b) {
    return InstanceModifiers((int)a | (int)b);
}

inline InstanceModifiers operator & (InstanceModifiers a, InstanceModifiers b) {
    return InstanceModifiers((int)a & (int)b);
}

void add_trees_to_tree_nodes(
    BatchResourceInstantiator& bri,
    // std::list<SteinerPointInfo>& steiner_points,
    ResourceNameCycle& rnc,
    float min_dist_to_road,
    const StreetBvh2d& street_bvh,
    const GroundBvh& ground_bvh,
    const std::map<std::string, Node>& nodes,
    float scale,
    const std::string& key,
    const std::string& value,
    InstanceModifiers modifiers);

}
