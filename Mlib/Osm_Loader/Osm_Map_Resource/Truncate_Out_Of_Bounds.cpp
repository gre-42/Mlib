#include "Truncate_Out_Of_Bounds.hpp"
#include <Mlib/Geometry/Primitives/Axis_Aligned_Bounding_Box.hpp>
#include <Mlib/Iterator/Enumerate.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Bounds_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Elements.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Nodes_And_Ways.hpp>
#include <algorithm>
#include <ranges>

using namespace Mlib;

auto chunks_fulfilling_predicate(const auto& sequence, const auto& predicate) {
    return sequence 
        | std::views::chunk_by([&](auto&& a, auto&& b) { 
            return predicate(a) == predicate(b); 
        })
        | std::views::filter([&](auto&& chunk) { 
            return predicate(*chunk.begin()); 
        });
}

template <class TPos, class TNode>
void truncate_out_of_bounds_generic(
    Map<std::string, TNode>& nodes,
    Map<std::string, Way>& ways,
    const AxisAlignedBoundingBox<TPos, 2>& aabb)
{
    Map<std::string, Way> new_ways;
    auto node_is_outside = [&](const auto& node){ return !aabb.contains(node.second.position); };
    auto nd_exists = [&](const auto& nd){ return nodes.contains(nd); };
    std::erase_if(nodes, node_is_outside);
    std::erase_if(ways, [&](const auto& way){
        if (std::ranges::all_of(way.second.nd, nd_exists)) {
            return false;
        }
        if (way.second.nd.empty()) {
            throw std::runtime_error("Way is empty");
        }
        if (way.second.nd.front() == way.second.nd.back()) {
            return true;
        }
        for (const auto& [i, w1] : enumerate(chunks_fulfilling_predicate(way.second.nd, nd_exists))) {
            auto nd = std::list(w1.begin(), w1.end());
            if (nd.empty()) {
                throw std::runtime_error("Way chunk is empty");
            }
            if (nd.size() == 1) {
                continue;
            }
            new_ways.add(std::format("split_{}_{}", way.first, i), Way{std::move(nd), way.second.tags});
        }
        return true;
    });
    ways.merge(new_ways);
    // for (const auto& w : ways) {
    //     for (const auto& nd : w.second.nd) {
    //         if (!naws.nodes.contains(nd)) {
    //             throw std::runtime_error("Node with name \"" + nd + "\" is missing");
    //         }
    //     }
    // }
}

template <class TPos, class TNode>
void truncate_out_of_bounds_generic(
    Map<std::string, TNode>& nodes,
    Map<std::string, Way>& ways,
    const BoundsBvh& bounds_bvh)
{
    auto node_is_outside = [&](const auto& node){ return bounds_bvh.contains_large_margin(node.second.position); };
    std::erase_if(nodes, node_is_outside);
    std::erase_if(ways, [&](const auto& way){
        for (const auto& n : way.second.nd) {
            if (!nodes.contains(n)) {
                return true;
            }
        }
        auto m = [&](const auto& v) {
            return funpack(nodes.at(v).position);
        };
        auto ms = way.second.nd | std::views::transform(m);
        auto vec = ms | std::ranges::to<std::vector>();
        if (bounds_bvh.maybe_intersects_large_margin(vec.begin(), vec.end())) {
            return true;
        }
        return false;
    });
}

void Mlib::truncate_geo_out_of_bounds(
    NodesAndWays& naws,
    const AxisAlignedBoundingBox<double, 2>& aabb)
{
    truncate_out_of_bounds_generic<double>(naws.geo_nodes, naws.ways, aabb);
}

void Mlib::truncate_meters_out_of_bounds(
    NodesAndWays& naws,
    const AxisAlignedBoundingBox<CompressedScenePos, 2>& aabb)
{
    truncate_out_of_bounds_generic<CompressedScenePos>(naws.nodes, naws.ways, aabb);
}

void Mlib::truncate_meters_out_of_bounds(
    NodesAndWays& naws,
    const BoundsBvh& bounds_bvh)
{
    truncate_out_of_bounds_generic<CompressedScenePos>(naws.nodes, naws.ways, bounds_bvh);
}
