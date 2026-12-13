#pragma once
#include <cstdint>
#include <list>
#include <memory>
#include <unordered_map>

namespace Mlib {

template <typename TData, size_t... tshape>
class FixedArray;
template <class TPos>
class ColoredVertexArray;
class GroupAndName;
template <class TPos>
struct PositionAndMeshes;

template <class TPos>
std::list<PositionAndMeshes<TPos>> cluster_triangles_by_bvh(
    const std::list<std::shared_ptr<ColoredVertexArray<TPos>>>& cvas,
    size_t max_triangle_count,
    const GroupAndName& prefix);

template <class TPos>
std::unordered_map<uint32_t, std::list<std::shared_ptr<ColoredVertexArray<TPos>>>>
    triangle_cluster_count_groups(const std::list<std::shared_ptr<ColoredVertexArray<TPos>>>& cvas);

}
