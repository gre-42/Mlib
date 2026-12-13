#include "Cluster_Triangles_By_Bvh.hpp"
#include <Mlib/Geometry/Colored_Vertex.hpp>
#include <Mlib/Geometry/Mesh/Cluster/Cluster_Bvh.hpp>
#include <Mlib/Geometry/Mesh/Cluster/Clustered_Colored_Vertex_Arrays.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array.hpp>
#include <Mlib/Geometry/Mesh/Modifiers/Material_And_Morphology.hpp>
#include <Mlib/Geometry/Mesh/Modifiers/Position_And_Meshes.hpp>
#include <Mlib/Geometry/Primitives/Bvh.hpp>
#include <Mlib/Iterator/Enumerate.hpp>
#include <Mlib/Scene_Config/Bvh_Config.hpp>
#include <map>
#include <unordered_map>

using namespace Mlib;

template <class TPos>
struct TriangleElement {
    size_t index;
    const ColoredVertexArray<TPos>& cva;
};

template <class TPos>
std::list<PositionAndMeshes<TPos>> Mlib::cluster_triangles_by_bvh(
    const std::list<std::shared_ptr<ColoredVertexArray<TPos>>>& cvas,
    size_t max_triangle_count,
    const GroupAndName& prefix)
{
    std::list<PositionAndMeshes<TPos>> result;
    std::map<MaterialAndMorphology, std::list<std::shared_ptr<ColoredVertexArray<TPos>>>> grouped;
    for (const auto& cva : cvas) {
        auto mm = MaterialAndMorphology{cva->meta.material, cva->meta.morphology};
        grouped[mm].push_back(cva);
    }
    for (const auto& [mm, gcvas] : grouped) {
        Bvh<TPos, 3, TriangleElement<TPos>> bvh{ {(TPos)100.f, (TPos)100.f, (TPos)100.f}, BVH_LEVELS_100 };
        for (const auto& cva : gcvas) {
            ClusteredColoredVertexArrays<TPos>::check(*cva);
            for (const auto& [i, tri] : enumerate(cva->triangles)) {
                FixedArray<TPos, 3, 3> t{tri(0).position, tri(1).position, tri(2).position};
                bvh.insert(
                    AxisAlignedBoundingBox<TPos, 3>::from_points(t),
                    TriangleElement{i, *cva});
            }
        }
        size_t nelements = 0;
        std::unordered_map<const ColoredVertexArray<TPos>*, size_t> cva_nelements;
        size_t i = 0;
        cluster_bvh<TriangleElement<TPos>>(
            bvh,
            max_triangle_count,
            [&](const std::vector<TriangleElement<TPos>>& tris){
                ClusteredColoredVertexArrays<TPos> c;
                for (const auto& tri : tris) {
                    c.insert(tri.cva, tri.index);
                }
                auto ccva = c.create_cva(mm, prefix + std::to_string(i++));
                if (ccva->meta.material.aggregate_mode != AggregateMode::NODE_BVH_TRIANGLES) {
                    throw std::runtime_error("cluster_triangles_by_bvh: aggregate mode is not \"NODE_BVH_TRIANGLES\"");
                }
                ccva->meta.material.aggregate_mode = AggregateMode::NONE;
                for (const auto& cva : c.cvas) {
                    ++cva_nelements[cva];
                }
                nelements += ccva->nelements();
                if (nelements > 1'000'000) {
                    for (const auto& [cva, nelements] : cva_nelements) {
                        lerr() << "Name: " << cva->meta.name.full_name() << ", #elements: " << nelements;
                    }
                    throw std::runtime_error("cluster_triangles_by_bvh: too many elements: " + std::to_string(nelements));
                }
                result.emplace_back(PositionAndMeshes<TPos>::from_cva(ccva));
            });
    }
    return result;
}

template <class TPos>
std::unordered_map<uint32_t, std::list<std::shared_ptr<ColoredVertexArray<TPos>>>>
    Mlib::triangle_cluster_count_groups(const std::list<std::shared_ptr<ColoredVertexArray<TPos>>>& cvas)
{
    std::unordered_map<uint32_t, std::list<std::shared_ptr<ColoredVertexArray<TPos>>>> result;
    for (const auto& cva : cvas) {
        result[cva->meta.morphology.max_triangle_count].push_back(cva);
    }
    return result;
}

template std::list<PositionAndMeshes<float>> Mlib::cluster_triangles_by_bvh(
    const std::list<std::shared_ptr<ColoredVertexArray<float>>>& cvas,
    size_t max_triangle_count,
    const GroupAndName& prefix);

template std::list<PositionAndMeshes<CompressedScenePos>> Mlib::cluster_triangles_by_bvh(
    const std::list<std::shared_ptr<ColoredVertexArray<CompressedScenePos>>>& cvas,
    size_t max_triangle_count,
    const GroupAndName& prefix);

template std::unordered_map<uint32_t, std::list<std::shared_ptr<ColoredVertexArray<float>>>>
    Mlib::triangle_cluster_count_groups(const std::list<std::shared_ptr<ColoredVertexArray<float>>>& cvas);

template std::unordered_map<uint32_t, std::list<std::shared_ptr<ColoredVertexArray<CompressedScenePos>>>>
    Mlib::triangle_cluster_count_groups(const std::list<std::shared_ptr<ColoredVertexArray<CompressedScenePos>>>& cvas);
