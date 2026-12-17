#pragma once
#include <Mlib/Geometry/Billboard_Id.hpp>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Mlib {

template <class TData>
class VisibilityCheck;
struct Material;
struct Morphology;
struct SceneGraphConfig;
enum class ExternalRenderPassType: uint32_t;
template <class TData, size_t tndim>
class ExtremalAxisAlignedBoundingBox;
template <class TData>
class Frustum3D;
template <class T>
class VariableAndHash;

template <class TData>
class FrustumVisibilityCheck {
public:
    explicit FrustumVisibilityCheck(const VisibilityCheck<TData>& vc);
    bool is_visible(
        const VariableAndHash<std::string>& object_name,
        const Material& material,
        const Morphology& morphology,
        BillboardId billboard_id,
        const SceneGraphConfig& scene_graph_config,
        ExternalRenderPassType external_render_pass,
        const ExtremalAxisAlignedBoundingBox<TData, 3>& aabb) const;
private:
    const VisibilityCheck<TData>& vc_;
    Frustum3D<TData> frustum_;
};

}
