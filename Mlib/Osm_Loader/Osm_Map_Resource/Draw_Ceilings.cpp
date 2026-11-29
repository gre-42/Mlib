#include "Draw_Ceilings.hpp"
#include <Mlib/Geometry/Material.hpp>
#include <Mlib/Geometry/Material_Configuration/Material_Colors.hpp>
#include <Mlib/Geometry/Morphology.hpp>
#include <Mlib/Geometry/Physics_Material.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Building_Part_Type.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Buildings_Ceiling_Or_Ground.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Map_Resource_Helpers.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Resource_Config.hpp>
#include <stdexcept>
#ifndef WITHOUT_GRAPHICS
#include <Mlib/Resource_Context/Rendering_Context.hpp>
#include <Mlib/OpenGL/Resource_Managers/Rendering_Resources.hpp>
#endif

using namespace Mlib;

void Mlib::draw_ceilings(
    std::list<std::shared_ptr<TriangleList<CompressedScenePos>>>& tls_buildings,
    const std::map<OrderableFixedArray<CompressedScenePos, 2>, FixedArray<CompressedScenePos, 3>>& displacements,
    const OsmResourceConfig& config,
    const std::list<BuildingRelation>& building_relations,
    const Morphology& morphology,
    const std::map<std::string, Node>& nodes,
    const std::string& contour_triangles_filename,
    const std::string& contour_filename,
    const std::string& triangle_filename,
    ContourDetectionStrategy contour_detection_strategy)
{
    if (config.ceiling_texture.empty()) {
        throw std::runtime_error("Ceiling texture empty");
    }
    #ifndef WITHOUT_GRAPHICS
    auto& primary_rendering_resources = RenderingContextStack::primary_rendering_resources();
    #endif
    for (auto type : { DrawBuildingPartType::BOTTOM, DrawBuildingPartType::CEILING }) {
        draw_buildings_ceiling_or_ground(
            tls_buildings,
            &displacements,
            Material{
                #ifndef WITHOUT_GRAPHICS
                .textures_color = { { primary_rendering_resources.get_texture_descriptor(config.ceiling_texture.variable_and_hash()) } },
                #endif
                .occluder_pass = ExternalRenderPassType::LIGHTMAP_BLACK_GLOBAL_STATIC,
                .aggregate_mode = (config.object_cluster_width == 0)
                    ? AggregateMode::SORTED_CONTINUOUSLY
                    : AggregateMode::NODE_OBJECT,
                .shading = material_shading(RawShading::CEILING, config.shading_factors),
                .draw_distance_noperations = 1000}.compute_color_mode(),
            morphology,
            building_relations,
            nodes,
            config.scale,
            config.triangulation_scale,
            config.uv_scale_ceiling,
            1.f,                        // uv_period
            config.max_wall_width,
            type,
            contour_triangles_filename,
            contour_filename,
            triangle_filename,
            contour_detection_strategy);
    }
}
