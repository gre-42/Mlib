#pragma once
#include <Mlib/Geometry/Billboard_Id.hpp>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Mlib {

template <class TData, size_t tndim>
class ExtremalAxisAlignedBoundingBox;
template <class TData>
class Frustum3D;
struct Material;
struct Morphology;
struct SceneGraphConfig;
enum class ExternalRenderPassType: uint32_t;
template <class TData>
class VisibilityCheck;
template <class T>
class VariableAndHash;

template <class TData>
bool is_visible(
    const VisibilityCheck<TData>& vc,
    const VariableAndHash<std::string>& object_name,
    const Material& material,
    const Morphology& morphology,
    BillboardId billboard_id,
    const SceneGraphConfig& scene_graph_config,
    ExternalRenderPassType external_render_pass,
    const Frustum3D<TData>* frustum,
    const ExtremalAxisAlignedBoundingBox<TData, 3>* aabb);

}
