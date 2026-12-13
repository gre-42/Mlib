#include "Cluster_Triangles_By_Grid.hpp"
#include <Mlib/Geometry/Colored_Vertex.hpp>
#include <Mlib/Geometry/Material.hpp>
#include <Mlib/Geometry/Mesh/Cluster/Clustered_Colored_Vertex_Arrays.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array.hpp>
#include <Mlib/Geometry/Mesh/Modifiers/Material_And_Morphology.hpp>
#include <Mlib/Geometry/Mesh/Modifiers/Merge_Meshes.hpp>
#include <Mlib/Geometry/Mesh/Modifiers/Position_And_Meshes.hpp>
#include <Mlib/Iterator/Enumerate.hpp>
#include <Mlib/Strings/Group_And_Name.hpp>
#include <unordered_map>

using namespace Mlib;

template <class TPos>
std::list<PositionAndMeshes<TPos>> Mlib::cluster_triangles_by_grid(
    const std::list<std::shared_ptr<ColoredVertexArray<TPos>>>& cvas,
    const std::function<FixedArray<TPos, 3>(const FixedArray<ColoredVertex<TPos>, 3>&)>& get_cluster_center,
    const GroupAndName& prefix)
{
    std::unordered_map<OrderableFixedArray<TPos, 3>, std::map<MaterialAndMorphology, ClusteredColoredVertexArrays<TPos>>> clustered;
    for (const auto& cva : cvas) {
        ClusteredColoredVertexArrays<TPos>::check(*cva);
        auto mm = MaterialAndMorphology{cva->meta.material, cva->meta.morphology};
        for (const auto& [i, tri] : enumerate(cva->triangles)) {
            auto center = get_cluster_center(*tri);
            auto& cluster = clustered[make_orderable(center)][mm];
            cluster.insert(*cva, i);
        }
    }
    size_t i = 0;
    std::list<PositionAndMeshes<TPos>> result;
    for (const auto& [center, lists] : clustered) {
        size_t nelements = 0;
        std::unordered_map<const ColoredVertexArray<TPos>*, size_t> cva_nelements;
        auto& pm = result.emplace_back(center);
        for (const auto& [mm, c] : lists) {
            auto& ccva = pm.cvas[mm.material.continuous_blending_z_order].emplace_back(
                c.create_cva(mm, prefix + std::to_string(i++)));
            if (ccva->meta.material.aggregate_mode != AggregateMode::NODE_GRID_TRIANGLES) {
                throw std::runtime_error("cluster_triangles_by_grid: aggregate mode is not \"NODE_GRID_TRIANGLES\"");
            }
            ccva->meta.material.aggregate_mode = AggregateMode::NONE;
            for (const auto& cva : c.cvas) {
                ++cva_nelements[cva];
            }
            nelements += ccva->nelements();
        }
        if (nelements > 1'000'000) {
            for (const auto& [cva, nelements] : cva_nelements) {
                lerr() << "Name: " << cva->meta.name.full_name() << ", #elements: " << nelements;
            }
            throw std::runtime_error("cluster_triangles_by_grid: too many elements: " + std::to_string(nelements));
        }
    }
    return result;
}

template std::list<PositionAndMeshes<float>> Mlib::cluster_triangles_by_grid<float>(
    const std::list<std::shared_ptr<ColoredVertexArray<float>>>& cvas,
    const std::function<FixedArray<float, 3>(const FixedArray<ColoredVertex<float>, 3>&)>& get_cluster_id,
    const GroupAndName& prefix);

template std::list<PositionAndMeshes<CompressedScenePos>> Mlib::cluster_triangles_by_grid<CompressedScenePos>(
    const std::list<std::shared_ptr<ColoredVertexArray<CompressedScenePos>>>& cvas,
    const std::function<FixedArray<CompressedScenePos, 3>(const FixedArray<ColoredVertex<CompressedScenePos>, 3>&)>& get_cluster_id,
    const GroupAndName& prefix);
