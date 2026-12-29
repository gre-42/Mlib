#pragma once
#include <map>
#include <string>

namespace Mlib {

class ResourceNameCycle;
class BatchResourceInstantiator;
struct Node;
struct Way;
class StreetBvh2d;
class GroundBvh;

void add_trees_to_forest_outlines(
    BatchResourceInstantiator& bri,
    // std::list<SteinerPointInfo>& steiner_points,
    ResourceNameCycle& rnc,
    double min_dist_to_road,
    const StreetBvh2d& street_bvh,
    const GroundBvh& ground_bvh,
    const std::map<std::string, Node>& nodes,
    const std::map<std::string, Way>& ways,
    double tree_distance,
    double tree_inwards_distance,
    double scale);

void add_cars_to_parking_aisles(
    BatchResourceInstantiator& bri,
    // std::list<SteinerPointInfo>& steiner_points,
    ResourceNameCycle& rnc,
    double min_dist_to_road,
    double min_dist_to_parking_car,
    const StreetBvh2d& street_bvh,
    const GroundBvh& ground_bvh,
    const std::map<std::string, Node>& nodes,
    const std::map<std::string, Way>& ways,
    double car_distance,
    double car_inwards_distance,
    double scale);

}
