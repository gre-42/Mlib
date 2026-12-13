#include "Aggregate_Mode.hpp"
#include <format>
#include <map>
#include <stdexcept>

using namespace Mlib;

AggregateMode Mlib::aggregate_mode_from_string(const std::string& str) {
    static const std::map<std::string, AggregateMode> m{
        {"none", AggregateMode::NONE},
        {"once", AggregateMode::ONCE},
        {"sorted", AggregateMode::SORTED_CONTINUOUSLY},
        {"instances_once", AggregateMode::INSTANCES_ONCE},
        {"instances_sorted", AggregateMode::INSTANCES_SORTED_CONTINUOUSLY},
        {"node_object", AggregateMode::NODE_OBJECT},
        {"node_grid_triangles", AggregateMode::NODE_GRID_TRIANGLES},
        {"node_bvh_triangles", AggregateMode::NODE_BVH_TRIANGLES},
        {"object_mask", AggregateMode::OBJECT_MASK},
        {"instances_mask", AggregateMode::INSTANCES_MASK}};
    auto it = m.find(str);
    if (it == m.end()) {
        throw std::runtime_error("Unknown aggregate mode: \"" + str + '"');
    }
    return it->second;
}

std::string Mlib::aggregate_mode_to_string(AggregateMode aggregate_mode) {
    switch (aggregate_mode) {
    case AggregateMode::NONE: return "none";
    case AggregateMode::ONCE: return "once";
    case AggregateMode::SORTED_CONTINUOUSLY: return "sorted";
    case AggregateMode::INSTANCES_ONCE: return "instances_once";
    case AggregateMode::INSTANCES_SORTED_CONTINUOUSLY: return "instances_sorted";
    case AggregateMode::NODE_OBJECT: return "node_object";
    case AggregateMode::NODE_GRID_TRIANGLES: return "node_grid_triangles";
    case AggregateMode::NODE_BVH_TRIANGLES: return "node_bvh_triangles";
    case AggregateMode::OBJECT_MASK: return "object_mask";
    case AggregateMode::INSTANCES_MASK: return "instances_mask";
    }
    throw std::runtime_error(std::format("Unknown aggregate mode: \"{}\"", (int)aggregate_mode));
}
