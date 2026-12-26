#pragma once
#include <Mlib/Geometry/Material/Blend_Distances.hpp>
#include <Mlib/Geometry/Physics_Material.hpp>
#include <Mlib/Math/Orderable_Fixed_Array.hpp>
#include <Mlib/Os/Io/Safe_Archiver.hpp>
#include <compare>
#include <cstddef>

namespace Mlib {

struct Morphology {
    PhysicsMaterial physics_material = PhysicsMaterial::NONE;
    SquaredStepDistances center_distances2 = default_step_distances2;
    float max_triangle_distance = INFINITY;
    uint32_t max_triangle_count = 0;
    float object_cluster_width = 0.f;
    float triangle_cluster_width = 0.f;
    std::partial_ordering operator <=> (const Morphology&) const = default;
    template <class Archive>
    void serialize(Archive& archiver) {
        SafeArchiver archive{archiver};
        archive(physics_material);
        archive(center_distances2);
        archive(max_triangle_distance);
        archive(max_triangle_count);
        archive(object_cluster_width);
        archive(triangle_cluster_width);
    }
};

Morphology& operator += (Morphology& a, PhysicsMaterial b);
Morphology& operator -= (Morphology& a, PhysicsMaterial b);
Morphology operator + (const Morphology& a, PhysicsMaterial b);
Morphology operator - (const Morphology& a, PhysicsMaterial b);

}
