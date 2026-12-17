#include "Is_Visible.hpp"
#include <Mlib/Geometry/Material.hpp>
#include <Mlib/Geometry/Morphology.hpp>
#include <Mlib/Geometry/Primitives/Extremal_Axis_Aligned_Bounding_Box.hpp>
#include <Mlib/Scene_Config/Scene_Graph_Config.hpp>
#include <Mlib/Scene_Graph/Culling/Visibility_Check.hpp>
#include <Mlib/Scene_Graph/Interfaces/IRenderable_Hider.hpp>
#include <Mlib/Testing/Assert.hpp>
#include <stdexcept>

using namespace Mlib;

template <class TData>
bool Mlib::is_visible(
    const VisibilityCheck<TData>& vc,
    const VariableAndHash<std::string>& object_name,
    const Material& material,
    const Morphology& morphology,
    BillboardId billboard_id,
    const SceneGraphConfig& scene_graph_config,
    ExternalRenderPassType external_render_pass,
    const Frustum3D<TData>* frustum,
    const ExtremalAxisAlignedBoundingBox<TData, 3>* aabb)
{
    if ((billboard_id == BILLBOARD_ID_NONE) != material.billboard_atlas_instances.empty()) {
        throw std::runtime_error(
            "Material " + material.identifier() +
            " (0): Billboard id = " + std::to_string(billboard_id) +
            ", atlas size = " + std::to_string(material.billboard_atlas_instances.size()));
    }
    #ifndef WITHOUT_GRAPHICS
    if ((scene_graph_config.renderable_hider != nullptr) &&
        !scene_graph_config.renderable_hider->is_visible(object_name))
    {
        return false;
    }
    #endif
    auto rp = external_render_pass & ~ExternalRenderPassType::PRELOAD_MASK;
    auto preload = any(external_render_pass & ExternalRenderPassType::PRELOAD_MASK);
    if (rp != ExternalRenderPassType::STANDARD_AND_LOCAL_LIGHTMAP)
    {
        if (any(rp & ExternalRenderPassType::LIGHTMAP_ANY_MASK) ||
            any(rp & ExternalRenderPassType::DIRTMAP_MASK))
        {
            ExternalRenderPassType occluder_pass = material.get_occluder_pass(billboard_id, *object_name);
            return (occluder_pass & rp) == rp;
        }
        if (material.blend_mode == BlendMode::INVISIBLE) {
            return false;
        }
    }
    if (preload) {
        return true;
    }
    if (any(rp & ExternalRenderPassType::IMPOSTER_NODE)) {
        return morphology.center_distances2(1) == INFINITY;
    } else if (any(rp & ExternalRenderPassType::ZOOM_NODE)) {
        return morphology.center_distances2(0) == 0.f;
    } else if (any(rp & ExternalRenderPassType::STANDARD_MASK) ||
               (rp == ExternalRenderPassType::BILLBOARD_SCENE))
    {
        if (vc.orthographic()) {
            return true;
        }
        TData max_center_distance2 = (TData)material.max_center_distance2(billboard_id, morphology, *object_name);
        TData dist2 = vc.distance_squared();
        if (!((dist2 >= morphology.center_distances2(0)) && (dist2 < max_center_distance2))) {
            return false;
        }
        if (!frustum != !aabb) {
            throw std::runtime_error("Inconsistent frustum and AABB NAN-ness");
        }
        if (frustum == nullptr) {
            return true;
        } else {
            return aabb->full() || frustum->intersects(aabb->data());
        }
    }
    throw std::runtime_error("VisibilityCheck::is_visible received unknown render pass type");
}

template bool Mlib::is_visible<float>(
    const VisibilityCheck<float>& vc,
    const VariableAndHash<std::string>& object_name,
    const Material& material,
    const Morphology& morphology,
    BillboardId billboard_id,
    const SceneGraphConfig& scene_graph_config,
    ExternalRenderPassType external_render_pass,
    const Frustum3D<float>* frustum,
    const ExtremalAxisAlignedBoundingBox<float, 3>* aabb);

template bool Mlib::is_visible<double>(
    const VisibilityCheck<double>& vc,
    const VariableAndHash<std::string>& object_name,
    const Material& material,
    const Morphology& morphology,
    BillboardId billboard_id,
    const SceneGraphConfig& scene_graph_config,
    ExternalRenderPassType external_render_pass,
    const Frustum3D<double>* frustum,
    const ExtremalAxisAlignedBoundingBox<double, 3>* aabb);
