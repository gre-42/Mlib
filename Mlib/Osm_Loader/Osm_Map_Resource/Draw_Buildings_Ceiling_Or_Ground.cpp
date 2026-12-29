#include "Draw_Buildings_Ceiling_Or_Ground.hpp"
#include <Mlib/Geometry/Exceptions/Triangle_Exception.hpp>
#include <Mlib/Geometry/Material.hpp>
#include <Mlib/Geometry/Material_Configuration/Base_Materials.hpp>
#include <Mlib/Geometry/Mesh/Compute_Area.hpp>
#include <Mlib/Geometry/Mesh/Poly_2_Tri_Wrapper/Point_Exception.hpp>
#include <Mlib/Geometry/Mesh/Triangle_List.hpp>
#include <Mlib/Geometry/Physics_Material.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Bounding_Info.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Compute_Area.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Building_Part_Type.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Building_Relation.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/For_Each_Building.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Smooth_Building_Levels.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Normal_Direction.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Map_Resource_Helpers.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Triangle_Lists.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Region_With_Margin.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Steiner_Point_Info.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Triangulate_Terrain_Or_Ceilings.hpp>
#include <Mlib/Scene_Config/Bvh_Config.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Triangle_Sampler/Terrain_Type.hpp>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace Mlib;

void Mlib::draw_buildings_ceiling_or_ground(
    std::list<std::shared_ptr<TriangleList<CompressedScenePos>>>& tls,
    const std::map<OrderableFixedArray<CompressedScenePos, 2>, FixedArray<CompressedScenePos, 3>>* displacements,
    const Material& material,
    const Morphology& morphology,
    const std::list<BuildingRelation>& building_relations,
    const std::map<std::string, Node>& nodes,
    float scale,
    float triangulation_scale,
    float uv_scale,
    float uv_period,
    float max_width,
    DrawBuildingPartType tpe,
    const std::string& contour_triangles_filename,
    const std::string& contour_filename,
    const std::string& triangle_filename,
    ContourDetectionStrategy contour_detection_strategy)
{
    size_t mid = 0;
    for (const auto& br : building_relations) {
        for_each_building(
            displacements,
            br,
            nodes,
            scale,
            max_width,
            tpe,
            BuildingDetailType::COMBINED,
            [&](const Building& bu){
                if (bu.way.nd.empty()) {
                    lerr() << "Building " << bu.id << ": outline is empty";
                    return false;
                }
                if (bu.way.nd.front() != bu.way.nd.back()) {
                    throw std::runtime_error("Cannot draw ceiling or ground of building " + bu.id + ": outline not closed");
                }
                if (bu.way.tags.contains("layer") &&
                    (safe_stoi(bu.way.tags.at("layer")) != 0))
                {
                    return false;
                }
                if ((tpe == DrawBuildingPartType::GROUND) &&
                    (bu.min_level != 0))
                {
                    return false;
                }
                return true;
            },
            [&](const Building& bu, const BuildingLevelOutline& sw, CompressedScenePos gz){
                if ((bu.min_level == 0) &&
                    (tpe == DrawBuildingPartType::BOTTOM))
                {
                    return;
                }
                std::vector<FixedArray<CompressedScenePos, 2>> outline;
                outline.reserve(sw.outline.size());
                for (const auto& v : sw.outline) {
                    outline.emplace_back(v.indented);
                }
                outline = removed_duplicates(outline);
                auto prefix = [&](){
                    switch (tpe) {
                        case DrawBuildingPartType::CEILING: return "ceiling_";
                        case DrawBuildingPartType::BOTTOM: return "bottom_";
                        case DrawBuildingPartType::GROUND: return "building_ground_";
                    }
                    throw std::runtime_error("Unknown building part type");
                }();
                auto normal_direction = [&](){
                    switch (tpe) {
                        case DrawBuildingPartType::CEILING:
                        case DrawBuildingPartType::GROUND: return NormalDirection::POSITIVE_Z;
                        case DrawBuildingPartType::BOTTOM: return NormalDirection::NEGATIVE_Z;
                    }
                    throw std::runtime_error("Unknown building part type");
                }();
                auto& tl = tls.emplace_back(std::make_shared<TriangleList<CompressedScenePos>>(
                    prefix + std::to_string(mid++),
                    material,
                    morphology + BASE_VISIBLE_TERRAIN_MATERIAL,
                    ModifierBacklog{}));
                auto tl_undefined = std::make_shared<TriangleList<CompressedScenePos>>(
                    "undefined",
                    material,
                    morphology + BASE_VISIBLE_TERRAIN_MATERIAL,
                    ModifierBacklog{});
                TerrainTypeTriangleList tl_terrain;
                tl_terrain.insert(TerrainType::UNDEFINED, tl_undefined);
                tl_terrain.insert(TerrainType::FLOWERS, tl);
                BoundingInfo bounding_info{
                    AxisAlignedBoundingBox<CompressedScenePos, 2>::empty(),
                    outline,
                    {},
                    (CompressedScenePos)5.f,    // border_width_explicit
                    (CompressedScenePos)42.f,   // border_width_auto
                    (CompressedScenePos)2.f };  // segment_length
                auto loutline = std::list<FixedArray<CompressedScenePos, 2>>(
                    outline.begin(), outline.end());
                if (compute_area_ccw(loutline, scale) < 0.) {
                    loutline.reverse();
                }
                try {
                    triangulate_terrain_or_ceilings(
                        tl_terrain,                                                      // tl_terrain
                        bounding_info,                                                   // bounding_info
                        {},                                                              // steiner_points
                        {},                                                              // bounding_contour
                        {},                                                              // hole_triangles
                        {{TerrainType::FLOWERS, TerrainType::UNDEFINED,                  // region_contours
                            (CompressedScenePos)0.f, loutline}},
                        scale,                                                           // scale
                        triangulation_scale,                                             // triangulation_scale
                        uv_scale,                                                        // uv_scale
                        uv_period,                                                       // uv_period
                        gz + sw.z,                                                       // z
                        normal_direction,                                                // normal_direction
                        parse_color(bu.way.tags, "color", building_color),               // color
                        contour_triangles_filename,                                      // contour_triangles_filename
                        contour_filename,                                                // contour_filename
                        triangle_filename,                                               // triangle_filename
                        TerrainType::UNDEFINED,                                          // bounding_terrain_type
                        [](const auto&){ return TerrainType::UNDEFINED; },               // default_terrain_type
                        {},                                                              // excluded_terrain_types
                        contour_detection_strategy,
                        {});                                                             // garden_margin
                } catch (const p2t::PointException& e) {
                    throw p2t::PointException{ e.point, "Could not triangulate building \"" + bu.id + "\": " + e.what() };
                } catch (const TriangleException<CompressedScenePos>& e) {
                    throw TriangleException<CompressedScenePos>{ e.a, e.b, e.c, "Could not triangulate building \"" + bu.id + "\": " + e.what() };
                } catch (const std::runtime_error& e) {
                    throw std::runtime_error{ "Could not triangulate building \"" + bu.id + "\": " + e.what() };
                }
                if (tl->triangles.empty()) {
                    std::stringstream sstr;
                    sstr <<
                        "Could not triangulate building \"" <<
                        bu.id << "\". " <<
                        "#nodes = " << bu.way.nd.size() <<
                        ", #outline = " << sw.outline.size();
                    throw std::runtime_error(sstr.str());
                }
            }
        );
    }
}
