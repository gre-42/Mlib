#pragma once
#include <Mlib/Array/Fixed_Array.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array.hpp>
#include <list>
#include <memory>
#include <unordered_map>

namespace Mlib {

template <class TPos>
struct PositionAndMeshes {
    FixedArray<TPos, 3> position;
    std::unordered_map<int, std::list<std::shared_ptr<ColoredVertexArray<TPos>>>> cvas;
    static PositionAndMeshes from_cva(std::shared_ptr<ColoredVertexArray<TPos>> cva)
    {
        return {cva->aabb().data().center(), {{cva->meta.material.continuous_blending_z_order, {cva}}}};
    }
};

}
