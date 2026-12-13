#pragma once
#include <Mlib/Geometry/Colored_Vertex.hpp>
#include <Mlib/Geometry/Material.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array.hpp>
#include <Mlib/Geometry/Mesh/Modifiers/Material_And_Morphology.hpp>
#include <Mlib/Strings/Group_And_Name.hpp>

namespace Mlib {

template <class TPos>
struct ClusteredColoredVertexArrays {
    std::list<const ColoredVertexArray<TPos>*> cvas;
    std::list<FixedArray<ColoredVertex<TPos>, 3>> triangles;
    std::list<FixedArray<uint8_t, 3>> discrete_triangle_texture_layers;
    std::list<FixedArray<float, 3>> alpha;
    std::list<FixedArray<float, 4>> interiormap_uvmaps;
    static void check(const ColoredVertexArray<TPos>& cva) {
        if (!cva.discrete_triangle_texture_layers.empty() &&
            (cva.discrete_triangle_texture_layers.size() != cva.triangles.size()))
        {
            throw std::runtime_error("cluster_triangles_by_grid: discrete_triangle_texture_layers size mismatch");
        }
        if (!cva.alpha.empty() &&
            (cva.alpha.size() != cva.triangles.size()))
        {
            throw std::runtime_error("cluster_triangles_by_grid: alpha size mismatch");
        }
        if (!cva.interiormap_uvmaps.empty() &&
            (cva.interiormap_uvmaps.size() != cva.triangles.size()))
        {
            throw std::runtime_error("cluster_triangles_by_grid: interiormap_uvmaps size mismatch");
        }
        if (cva.meta.modifier_backlog != ModifierBacklog{}) {
            throw std::runtime_error("cluster_triangles_by_grid: modifier_backlog is not empty: " + modifier_backlog_to_string(cva.meta.modifier_backlog));
        }
    }
    void insert(const ColoredVertexArray<TPos>& cva, size_t i) {
        if (i >= cva.triangles.size()) {
            throw std::runtime_error("Clustered triangle index out of bounds");
        }
        cvas.push_back(&cva);
        triangles.push_back(cva.triangles[i]);
        if (!cva.discrete_triangle_texture_layers.empty()) {
            discrete_triangle_texture_layers.push_back(cva.discrete_triangle_texture_layers[i]);
        }
        if (!cva.alpha.empty()) {
            alpha.push_back(cva.alpha[i]);
        }
        if (!cva.interiormap_uvmaps.empty()) {
            interiormap_uvmaps.push_back(cva.interiormap_uvmaps[i]);
        }
    }
    std::shared_ptr<ColoredVertexArray<TPos>> create_cva(
        const MaterialAndMorphology& mm,
        const GroupAndName& prefix) const
    {
        return std::make_shared<ColoredVertexArray<TPos>>(
            prefix,
            mm.material,
            mm.morphology,
            ModifierBacklog{},
            UUVector<FixedArray<ColoredVertex<TPos>, 4>>{},
            UUVector<FixedArray<ColoredVertex<TPos>, 3>>(triangles.begin(), triangles.end()),
            UUVector<FixedArray<ColoredVertex<TPos>, 2>>{},
            UUVector<FixedArray<std::vector<BoneWeight>, 3>>{},
            UUVector<FixedArray<float, 3>>{},
            UUVector<FixedArray<uint8_t, 3>>(discrete_triangle_texture_layers.begin(), discrete_triangle_texture_layers.end()),
            std::vector<UUVector<FixedArray<float, 3, 2>>>{},
            std::vector<UUVector<FixedArray<float, 3>>>{},
            UUVector<FixedArray<float, 3>>(alpha.begin(), alpha.end()),
            UUVector<FixedArray<float, 4>>(interiormap_uvmaps.begin(), interiormap_uvmaps.end()));
    }
};

}
