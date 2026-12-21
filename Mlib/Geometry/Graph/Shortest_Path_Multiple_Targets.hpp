#pragma once
#include <Mlib/Geometry/Graph/Points_And_Adjacency.hpp>
#include <vector>
#include <queue>
#include <limits>
#include <utility>
#include <cassert>

namespace Mlib {

template <class TPoint>
void shortest_path_multiple_targets(
    const PointsAndAdjacency<TPoint>& points_and_adjacency,
    const std::vector<size_t>& targets,
    std::vector<size_t>& predecessors,
    std::vector<typename TPoint::value_type>& total_distances)
{
    using TData = typename TPoint::value_type;
    using NodeDist = std::pair<TData, size_t>;
    
    const size_t num_nodes = points_and_adjacency.points.size();
    const TData inf = std::numeric_limits<TData>::max();

    predecessors.assign(num_nodes, SIZE_MAX);
    total_distances.assign(num_nodes, inf);

    std::priority_queue<NodeDist, std::vector<NodeDist>, std::greater<NodeDist>> pq;

    for (size_t target : targets) {
        if (target < num_nodes && total_distances[target] > static_cast<TData>(0.f)) {
            total_distances[target] = static_cast<TData>(0.f);
            pq.emplace(static_cast<TData>(0.f), target);
        }
    }

    while (!pq.empty()) {
        const auto [dist_i, i] = pq.top();
        pq.pop();

        // Skip outdated entry
        if (dist_i > total_distances[i]) {
            continue;
        }

        // column(i) is a std::map<size_t, TData> with incoming nodes (neighbor -> i)
        const auto& incoming_edges = points_and_adjacency.adjacency.column(i);
        for (const auto& [neighbor, weight] : incoming_edges) {
            assert(weight >= static_cast<TData>(0.f) && "Dijkstra requires non-negative edge weights");
            
            const TData new_dist = dist_i + weight;
            if (new_dist < total_distances[neighbor]) {
                total_distances[neighbor] = new_dist;
                predecessors[neighbor] = i;
                pq.emplace(new_dist, neighbor);
            }
        }
    }
}

}
