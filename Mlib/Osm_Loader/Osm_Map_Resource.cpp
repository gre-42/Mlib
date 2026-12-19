#include "Osm_Map_Resource.hpp"
#include <Mlib/Geography/Geographic_Coordinates.hpp>
#include <Mlib/Geometry/Coordinates/Normalized_Points_Fixed.hpp>
#include <Mlib/Geometry/Exceptions/Edge_Exception.hpp>
#include <Mlib/Geometry/Exceptions/Point_Exception.hpp>
#include <Mlib/Geometry/Exceptions/Triangle_Exception.hpp>
#include <Mlib/Geometry/Graph/Point_And_Flags.hpp>
#include <Mlib/Geometry/Graph/Points_And_Adjacency.hpp>
#include <Mlib/Geometry/Instance/Rendering_Dynamics.hpp>
#include <Mlib/Geometry/Material_Configuration/Base_Materials.hpp>
#include <Mlib/Geometry/Material_Configuration/Material_Colors.hpp>
#include <Mlib/Geometry/Mesh/Bone.hpp>
#include <Mlib/Geometry/Mesh/Cleanup/Modulo_Uv.hpp>
#include <Mlib/Geometry/Mesh/Cluster/Cluster_Meshes.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array_Filter.hpp>
#include <Mlib/Geometry/Mesh/Modifiers/Position_And_Meshes.hpp>
#include <Mlib/Geometry/Mesh/Plot.hpp>
#include <Mlib/Geometry/Mesh/Save_Obj.hpp>
#include <Mlib/Geometry/Mesh/Terrain_Uv.hpp>
#include <Mlib/Geometry/Mesh/Triangle_Largest_Cosine.hpp>
#include <Mlib/Geometry/Mesh/Triangle_List.hpp>
#include <Mlib/Geometry/Mesh/Triangles_Around.hpp>
#include <Mlib/Geometry/Mesh/Up_Axis.hpp>
#include <Mlib/Geometry/Primitives/Bounding_Sphere.hpp>
#include <Mlib/Images/Filters/Gaussian_Filter.hpp>
#include <Mlib/Images/StbImage1.hpp>
#include <Mlib/Images/StbImage3.hpp>
#include <Mlib/Iterator/Enumerate.hpp>
#include <Mlib/Math/Fixed_Cholesky.hpp>
#include <Mlib/Math/Fixed_Rodrigues.hpp>
#include <Mlib/Math/Transformation/Bijection.hpp>
#include <Mlib/Math/Transformation/Translation_Matrix.hpp>
#include <Mlib/Misc/Log.hpp>
#include <Mlib/Navigation/Navigation_Mesh_Builder.hpp>
#include <Mlib/OpenGL/Resources/Colored_Vertex_Array_Resource.hpp>
#include <Mlib/Os/Env.hpp>
#include <Mlib/Os/Io/Serialize/Serialize.hpp>
#include <Mlib/Os/Threads/Malloc_Map.hpp>
#include <Mlib/Os/Threads/Thread_Top.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Add_Bridge_Piers.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Add_Grass_Inside_Triangles.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Add_Grass_on_Steiner_Points.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Add_Models_To_Model_Nodes.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Add_Street_Steiner_Points.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Add_Trees_To_Forest_Outlines.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Add_Trees_To_Tree_Nodes.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Add_Trees_To_Zonemap.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Apply_Displacement_Map.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Apply_Heightmap_And_Smoothen.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Bounding_Info.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Bounds_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Calculate_Street_Spawn_Points.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Calculate_Terrain_Spawn_Points.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Calculate_Waypoint_Adjacency.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Colorize_Triangles_By_Physics_Material.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Delete_Backfacing_Triangles.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Boundary_Barriers.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Building_Part_Type.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Building_Walls.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Buildings_Ceiling_Or_Ground.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Ceilings.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Into_Street_Rectangles.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Roofs.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Streets.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Wall_Barriers.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Waysides.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Building_Relation.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Nodes_And_Ways.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Facade_Texture_Cycle.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Generate_Racing_Line_Playback.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Buildings_Or_Wall_Barriers.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Garden_Margin.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Map_Outer_Contour.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Morphology.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Terrain_Region_Contours.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Terrain_Way_Points.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Water_Region_Contours.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Ground_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Indent_Buildings.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Load_Racing_Line_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Node_Height_Binding.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Normal_Direction.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Insert.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Map_Resource_Helpers.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Resource_Config.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Triangle_Lists.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Parse_Osm_Xml.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Project_Nodes_Onto_Ways.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Racing_Line_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Region_With_Margin.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Report_Osm_Problems.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Road_Type.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Smoothen_Ways.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Steiner_Point_Info.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Street_Bvh_2d.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Street_Bvh_3d.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Street_Rectangle.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Street_Way_Point.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Styled_Road.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Terrain_Way_Points.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Transform_Osm_Nodes.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Triangulate_Terrain_Or_Ceilings.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Triangulate_Water.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Truncate_Out_Of_Bounds.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Vertex_Height_Binding.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Water_Type.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Way_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Way_Not_Found_Behavior.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Waysides_Surface.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Waysides_Vertex.hpp>
#include <Mlib/Physics/Units.hpp>
#include <Mlib/Regex/Split.hpp>
#include <Mlib/Resource_Context/Rendering_Context.hpp>
#include <Mlib/Scene_Graph/Containers/Scene.hpp>
#include <Mlib/Scene_Graph/Descriptors/Object_Resource_Descriptor.hpp>
#include <Mlib/Scene_Graph/Descriptors/Resource_Instance_Descriptor.hpp>
#include <Mlib/Scene_Graph/Elements/Animation_State.hpp>
#include <Mlib/Scene_Graph/Elements/Make_Scene_Node.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <Mlib/Scene_Graph/Instantiation/Child_Instantiation_Options.hpp>
#include <Mlib/Scene_Graph/Instantiation/Root_Instantiation_Options.hpp>
#include <Mlib/Scene_Graph/Joined_Way_Point_Sandbox.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Color_Cycle.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Triangle_Sampler/Collidable_Triangle_Sampler.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Triangle_Sampler/Renderable_Triangle_Sampler.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Triangle_Sampler/Resource_Name_Cycle.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Triangle_Sampler/Sample_Triangle_Interior_Instances.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Triangle_Sampler/Terrain_Triangles.hpp>
#include <Mlib/Scene_Graph/Resources/Scene_Node_Resources.hpp>
#include <Mlib/Scene_Graph/Spawn_Point.hpp>
#include <Mlib/Scene_Graph/Way_Point_Location.hpp>
#include <Mlib/Scene_Graph/Way_Point_Sandbox.hpp>
#include <Mlib/Strings/String_View_To_Number.hpp>
#include <Mlib/Strings/String_View_To_Scene_Pos.hpp>
#include <fstream>
#include <mutex>
#include <poly2tri/edge_exception.hpp>
#include <poly2tri/point_exception.hpp>
#include <stb_cpp/stb_array.hpp>
#include <stb_cpp/stb_image_load.hpp>
#ifndef WITHOUT_GRAPHICS
#include <Mlib/OpenGL/Resource_Managers/Rendering_Resources.hpp>
#endif

// #undef LOG_FUNCTION
// #undef LOG_INFO
// #define LOG_FUNCTION(msg) ::Mlib::Log log(msg, "LOG_OSM_MAP")
// #define LOG_INFO(msg) log.info(msg)

using namespace Mlib;

OsmMapResource::OsmMapResource(
    SceneNodeResources& scene_node_resources,
    const OsmResourceConfig& config,
    const std::string& debug_prefix,
    FileStorageType file_storage_type)
    : ISceneNodeResource{"OsmMapResource"}
    , hri_{ scene_node_resources, { 90.f * degrees, 0.f, 0.f }, config.scale }
    , scene_node_resources_{ scene_node_resources }
    , scale_{ config.scale }
    , max_imposter_texture_size_{ config.max_imposter_texture_size }
    , water_animation_duration_{ config.water.has_value() ? config.water->animation_duration : std::chrono::steady_clock::duration{0} }
    , normalization_matrix_{ uninitialized }
    , triangulation_normalization_matrix_{ uninitialized }
    , terrain_styles_{ config.triangle_sampler_resource_config }
{
    MALLOC_GUARD(malloc_guard, "OsmMapResource ctor, no cache");
    LOG_FUNCTION("OsmMapResource::OsmMapResource");
    NodesAndWays naws;
    OsmBounds osm_bounds{ config.scale };

    FunctionGuard fg{ "OSM map resource" };

    fg.update("Parse OSM XML");
    {
        BoundsBvh bounds_bvh;
        auto oobb = config.truncate_out_of_bounds
            ? NodeOutOfBoundsBehavior::IGNORE
            : NodeOutOfBoundsBehavior::THROW;
        for (const auto& [i, layer] : enumerate(config.filenames)) {
            NodesAndWays layer_naws;
            OsmBounds layer_bounds{ config.scale };
            parse_osm_xml(
                layer,
                layer_bounds,
                layer_naws.geo_nodes,
                layer_naws.ways,
                layer_naws.relations,
                oobb,
                LayerRole::GLOBAL,
                std::format("l{}_", i));
            auto old_bounds_empty = osm_bounds.empty();
            auto old_aabb = osm_bounds.lat_lon_aabb();
            osm_bounds.extend(layer_bounds.lat_lon_aabb());
            if (!layer_naws.geo_nodes.empty()) {
                if (!old_bounds_empty && !(old_aabb == osm_bounds.lat_lon_aabb())) {
                    throw std::runtime_error("OSM bounds extended, but nodes were already added");
                }
                if (config.truncate_out_of_bounds && !layer_bounds.empty()) {
                    truncate_geo_out_of_bounds(layer_naws, layer_bounds.lat_lon_aabb());
                }
            }
            if (config.truncate_out_of_bounds && !layer_bounds.empty() && !layer_naws.geo_nodes.empty()) {
                bounds_bvh.insert(TransformationMatrix<double, double, 2>::identity(), layer_bounds.meters_aabb(), config.truncation_margin);
            }
            transform_osm_nodes(layer_naws, osm_bounds.normalization_matrix());
            naws.merge(layer_naws);
        }
        for (const auto& [i, insert] : enumerate(config.insert)) {
            NodesAndWays inserted_naws;
            OsmBounds inserted_bounds{ config.scale };
            parse_osm_xml(
                insert.osm.local_path(),
                inserted_bounds,
                inserted_naws.geo_nodes,
                inserted_naws.ways,
                inserted_naws.relations,
                oobb,
                LayerRole::REGION,
                std::format("i{}_", i));
            if (inserted_bounds.empty()) {
                throw std::runtime_error(std::format("Inserted OSM has no bounds: \"{}\"", insert.osm.string()));
            }
            if (config.truncate_out_of_bounds) {
                truncate_geo_out_of_bounds(inserted_naws, inserted_bounds.lat_lon_aabb());
            }
            std::erase_if(
                inserted_naws.ways,
                [](const auto& way){ return way.second.tags.contains("name", "map-outer-contour"); });
            transform_osm_nodes(inserted_naws, insert.transform * inserted_bounds.normalization_matrix());
            if (config.truncate_out_of_bounds) {
                truncate_meters_out_of_bounds(inserted_naws, bounds_bvh);
                bounds_bvh.insert(insert.transform, inserted_bounds.meters_aabb(), config.truncation_margin);
            }
            naws.merge(inserted_naws);
        }
    }
    normalization_matrix_ = osm_bounds.normalization_matrix();
    triangulation_normalization_matrix_ = normalization_matrix_.pre_scaled(config.triangulation_scale);

    if (config.truncate_out_of_bounds) {
        truncate_meters_out_of_bounds(naws, osm_bounds.meters_aabb().casted<CompressedScenePos>());
    }

    fg.update("Smoothen ways");
    naws = smoothen_ways(naws, config);
    naws = indent_buildings(
        naws,
        config.indent_buildings_amount);
    const std::map<std::string, Node>& nodes = naws.nodes;
    const std::map<std::string, Way>& ways = naws.ways;
    const std::map<std::string, Relation>& relations = naws.relations;
    std::map<std::string, Node>& mnodes = naws.nodes;

    OsmTriangleLists osm_triangle_lists{config, ""};
    OsmTriangleLists air_triangle_lists{config, "_air"};
    tl_terrain_ = osm_triangle_lists.tl_terrain;
    std::list<std::shared_ptr<TriangleList<CompressedScenePos>>> tls_buildings;
    std::list<std::shared_ptr<TriangleList<CompressedScenePos>>> tls_wall_barriers;
    std::list<std::shared_ptr<TriangleList<CompressedScenePos>>> tls_bridge_piers;
    std::map<OrderableFixedArray<CompressedScenePos, 2>, NodeHeightBinding> node_height_bindings;
    std::unordered_map<FixedArray<CompressedScenePos, 3>*, VertexHeightBinding<CompressedScenePos>> vertex_height_bindings;
    std::list<SteinerPointInfo> steiner_points;
    std::list<StreetRectangle> street_rectangles;
    VerboseMap<WayPointSandbox, std::list<std::pair<StreetWayPoint, StreetWayPoint>>> way_point_edge_descriptors{
        "WayPointSandbox",
        [](auto k){ return way_point_sandbox_to_string(k); }
    };
    {
        auto model_triangles = [&scene_node_resources](const VariableAndHash<std::string>& resource_name) -> UUVector<FixedArray<ColoredVertex<float>, 3>>& {
            auto scvas = scene_node_resources.get_arrays(resource_name, ColoredVertexArrayFilter{})->scvas;
            auto dcvas = scene_node_resources.get_arrays(resource_name, ColoredVertexArrayFilter{})->dcvas;
            if (scvas.size() != 1) {
                throw std::runtime_error('"' + *resource_name + "\" does not have exactly one single-precision mesh");
            }
            if (!dcvas.empty()) {
                throw std::runtime_error('"' + *resource_name + "\" has a double-precision mesh");
            }
            return scvas.front()->triangles;
        };
        auto& tunnel_pipe = model_triangles(config.tunnel_pipe_resource_name);
        auto& tunnel_bdry = model_triangles(config.tunnel_bdry_resource_name);
        std::list<FixedArray<CompressedScenePos, 2, 2>> way_segments;
        ResourceNameCycle stop_signs{ config.stop_sign_resource_names };
        RacingLineBvh racing_line_bvh;
        if (!config.racing_line_track.empty()) {
            load_racing_line_bvh(config.racing_line_track, normalization_matrix_, racing_line_bvh);
        }

        // draw_nodes(vertices, nodes, ways);
        // draw_test_lines(vertices, 0.02);
        // draw_ways(vertices, nodes, ways, 0.002);
        try {
            fg.update("Draw streets");
            DrawStreets{DrawStreetsInput{
                config,
                scene_node_resources,
                osm_triangle_lists,
                air_triangle_lists,
                *hri_.bri,
                street_rectangles,
                node_height_bindings,
                way_point_edge_descriptors,
                tunnel_pipe,
                tunnel_bdry,
                way_segments,
                racing_line_bvh,
                config.street_surface_central_resource_names,
                config.street_surface_endpoint0_resource_names,
                config.street_surface_endpoint1_resource_names,
                config.street_bumps_central_resource_names,
                config.street_bumps_endpoint0_resource_names,
                config.street_bumps_endpoint1_resource_names,
                nodes,
                ways,
                config.scale,
                config.uv_scale_street,
                config.uv_scale_crossings,
                config.default_street_width,
                config.default_lane_width,
                config.default_tunnel_pipe_width,
                config.default_tunnel_pipe_height,
                config.only_raceways_and_walls,
                config.highway_name_pattern,
                config.excluded_highways,
                config.path_tags,
                config.included_aeroways,
                config.curb_alpha,
                config.curb2_alpha,
                config.curb_uv,
                config.curb2_uv,
                config.curb_color,
                config.racing_line_width_x,
                config.racing_line_scale_y,
                stop_signs,
                config.with_height_bindings,
                config.driving_direction,
                config.layer_heights,
                config.use_terrain_holes
            }};
        } catch (const PointException<CompressedScenePos, 3>& e) {
            handle_point_exception3(e, "Could not draw streets");
        } catch (const TriangleException<CompressedScenePos>& e) {
            handle_triangle_exception(e, "Could not draw streets");
        }
        try {
            auto b = config.insert.empty()
                ? WayNotFoundBehavior::THROW
                : WayNotFoundBehavior::WARN;
            project_nodes_onto_ways(mnodes, way_segments, config.scale, b);
        } catch (const PointException<CompressedScenePos, 2>& e) {
            handle_point_exception2(e, "Could not project nodes onto way");
        }
    }

    report_osm_problems(nodes, ways);

    std::list<BuildingRelation> buildings;
    std::list<BuildingRelation> wall_barriers;
    if (config.with_buildings || config.with_roofs || config.with_ceilings) {
        FacadeTextureCycle entrance_ftc{ config.entrance_textures };
        FacadeTextureCycle middle_ftc{ config.facade_textures };
        fg.update("Get buildings");
        buildings = get_buildings_or_wall_barriers(
            BuildingType::BUILDING,
            nodes,
            ways,
            relations,
            config.scale,
            config.max_wall_width,
            config.building_bottom,
            config.default_building_top,
            config.default_snap_building_height,
            config.uv_scale_facade,
            config.socle_height,
            config.socle_textures,
            config.default_roof_9_2_max_building_height,
            config.default_roof_9_2.has_value()
                ? &*config.default_roof_9_2
                : nullptr,
            entrance_ftc,
            middle_ftc,
            config.default_building_vertical_subdivision);
    }
    {
        FacadeTextureCycle ftc({});
        fg.update("Get wall barriers");
        wall_barriers = get_buildings_or_wall_barriers(
            BuildingType::WALL_BARRIER,
            {},         // nodes
            ways,
            {},         // relations
            NAN,        // scale
            NAN,        // max_wall_width,
            config.building_bottom,
            config.default_barrier_top,
            config.default_snap_barrier_height,
            config.uv_scale_barrier_wall,
            NAN,        // socle_height
            {},
            INFINITY,   // default_roof_9_2_max_building_height
            nullptr,
            ftc,
            ftc,
            VerticalSubdivision::NONE);
    }

    fg.update("Determine terrain region contours");
    std::list<RegionWithMargin<TerrainType, std::list<FixedArray<CompressedScenePos, 2>>>> terrain_region_contours =
        get_terrain_region_contours(nodes, ways);
    WayBvh terrain_region_contours_bvh;
    for (const auto& contour : terrain_region_contours) {
        terrain_region_contours_bvh.add_path(contour.geometry);
    }

    GetMorphology get_building_morphology{
        Morphology{
            .physics_material = PhysicsMaterial::NONE,
            .center_distances2 = SquaredStepDistances::from_distances(0.f, 300.f),
            .object_cluster_width = config.object_cluster_width
        },
        Morphology{
            .physics_material = PhysicsMaterial::NONE,
            .center_distances2 = SquaredStepDistances::from_distances(300.f, INFINITY),
            .object_cluster_width = config.object_cluster_width
        },
        Morphology{
            .physics_material = PhysicsMaterial::NONE,
            .center_distances2 = SquaredStepDistances::from_distances(0.f, INFINITY),
            .object_cluster_width = config.object_cluster_width
        }};

    if (config.with_buildings) {
        for (const auto& br : buildings) {
            for (const auto& [bu, _] : br.elements) {
                if (bu.way.nd.empty()) {
                    lerr() << "Building " << bu.id << " is empty";
                } else if (bu.way.nd.front() != bu.way.nd.back()) {
                    lerr() << "Building " << bu.id << " has no closed outline";
                }
            }
        }
        fg.update("Draw building ground");
        try {
            draw_buildings_ceiling_or_ground(
                osm_triangle_lists.tls_buildings_ground,
                nullptr,
                Material{},
                get_building_morphology[BuildingDetailType::COMBINED],
                buildings,
                nodes,
                config.scale,
                config.triangulation_scale,
                config.uv_scale_ceiling,
                1.f,                     // uv_period
                config.max_wall_width,
                DrawBuildingPartType::GROUND,
                getenv_default("BUILDING_CONTOUR_TRIANGLES_FILENAME", ""),
                getenv_default("BUILDING_CONTOUR_FILENAME", ""),
                getenv_default("BUILDING_TRIANGLE_FILENAME", ""),
                config.contour_detection_strategy);
        } catch (const PointException<CompressedScenePos, 2>& e) {
            handle_point_exception2(e, "Could not triangulate building ground (BUILDING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const p2t::PointException& e) {
            handle_point_exception(e, "Could not triangulate building ground (BUILDING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const EdgeException<CompressedScenePos>& e) {
            handle_edge_exception(e, "Could not triangulate building ground (BUILDING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const p2t::EdgeException& e) {
            handle_edge_exception(e, "Could not triangulate building ground (BUILDING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const TriangleException<CompressedScenePos>& e) {
            handle_triangle_exception(e, "Could not triangulate building ground (BUILDING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        }
    }

    auto all_hole_triangles = osm_triangle_lists.all_hole_triangles();
    auto street_hole_triangles = osm_triangle_lists.street_hole_triangles();
    auto building_hole_triangles = osm_triangle_lists.building_hole_triangles();
    auto ocean_ground_triangles = osm_triangle_lists.ocean_ground_triangles();
    StreetBvh2d all_holes_bvh{all_hole_triangles};
    StreetBvh2d ground_street_bvh{street_hole_triangles};
    StreetBvh2d air_bvh{air_triangle_lists.street_hole_triangles()};
    StreetBvh2d entrance_bvh{ osm_triangle_lists.entrance_triangles() };

    // if (forest_outline_tree_distance != INFINITY) {
    //     add_grass_outlines(
    //         resource_instance_positions_,
    //         steiner_points,
    //         nodes,
    //         ways,
    //         continuous_vegetation,
    //         forest_outline_tree_distance / 3,
    //         forest_outline_tree_inwards_distance * 5,
    //         scale);
    // }
    if (config.raceway_beacon_distance != INFINITY) {
        fg.update("Add beacons to raceways");
        add_beacons_to_raceways(
            scene_node_resources,
            *hri_.bri,
            nodes,
            ways,
            config.raceway_beacon_distance,
            config.scale);
    }
    {
        fg.update("Draw wall barriers");
        draw_wall_barriers(
            tls_wall_barriers,
            &steiner_points,
            vertex_height_bindings,
            Material{
                .occluded_pass = ExternalRenderPassType::LIGHTMAP_BLOBS,
                .occluder_pass = ExternalRenderPassType::LIGHTMAP_BLACK_GLOBAL_STATIC,
                .aggregate_mode = AggregateMode::NODE_GRID_TRIANGLES,
                .shading = material_shading(PhysicsMaterial::SURFACE_BASE_STONE, config.shading_factors),
                .draw_distance_noperations = 1000},
            Morphology{
                .physics_material = PhysicsMaterial::NONE,
                .triangle_cluster_width = config.medium_triangle_cluster_width
            },
            wall_barriers,
            nodes,
            config.scale,
            config.uv_scale_barrier_wall,
            config.max_wall_width,
            config.barrier_styles);
    }
    if (!config.boundary_barrier_style.empty()) {
        fg.update("Draw boundary barriers");
        try {
            draw_boundary_barriers(
                tls_wall_barriers,
                street_hole_triangles,
                Material{
                    .occluded_pass = ExternalRenderPassType::LIGHTMAP_BLOBS,
                    .occluder_pass = ExternalRenderPassType::LIGHTMAP_BLACK_GLOBAL_STATIC,
                    .aggregate_mode = AggregateMode::NODE_GRID_TRIANGLES,
                    .shading = material_shading(PhysicsMaterial::SURFACE_BASE_STONE, config.shading_factors),
                    .draw_distance_noperations = 1000},
                Morphology{
                    .physics_material = PhysicsMaterial::NONE,
                    .triangle_cluster_width = config.medium_triangle_cluster_width
                },
                config.scale,
                config.uv_scale_barrier_wall,
                config.boundary_barrier_height,
                config.barrier_styles.get(config.boundary_barrier_style),
                config.contour_detection_strategy);
        } catch (const EdgeException<CompressedScenePos>& e) {
            handle_edge_exception(e, "Could not draw boundary barriers");
        }
    }

    std::vector<FixedArray<CompressedScenePos, 2>> map_outer_contour = get_map_outer_contour(
        nodes,
        ways);
    BoundingInfo bounding_info{
        osm_bounds.meters_aabb().casted<CompressedScenePos>(),
        map_outer_contour,
        nodes,
        (CompressedScenePos)100.,   // border_width_explicit
        (CompressedScenePos)10.,    // border_width_auto
        (CompressedScenePos)50. };

    auto draw_terrain_triangles = [&config](TriangleList<CompressedScenePos>& dest, const std::list<FixedArray<ColoredVertex<CompressedScenePos>, 3>>& source){
        for (const auto& t : source) {
            auto uv = terrain_uv<CompressedScenePos, double>(
                t(0).position,
                t(1).position,
                t(2).position,
                config.scale,
                config.uv_scale_terrain,
                config.uv_period_terrain,
                UpAxis::Z);
            dest.draw_triangle_wo_normals(
                t(0).position,
                t(1).position,
                t(2).position,
                Colors::from_rgb(terrain_color),
                Colors::from_rgb(terrain_color),
                Colors::from_rgb(terrain_color),
                uv[0],
                uv[1],
                uv[2]);
        }
    };
    if (config.with_terrain) {
        // save_obj("/tmp/tl_tunnel_entrance.obj", IndexedFaceSet<float, size_t>{osm_triangle_lists.tl_tunnel_entrance->triangles_});
        // {
        //     size_t i = 0;
        //     for (const auto& e : osm_triangle_lists.tl_street.list()) {
        //         save_obj("/tmp/tl_street_" + std::to_string(i) + ".obj", IndexedFaceSet<float, size_t>{e.styled_road.triangle_list->triangles_});
        //         ++i;
        //         for (const auto& t : e.styled_road.triangle_list->triangles_) {
        //             for (const auto& v : t.flat_iterable()) {
        //                 if (max(abs(v.position - FixedArray<float, 3>{-0.627685, 1.276513, 0.000000})) < 1e-6) {
        //                     lerr() << std::setprecision(15) << v;
        //                 }
        //             }
        //         }
        //     }
        // }
        // {
        //     size_t i = 0;
        //     for (const auto& e : osm_triangle_lists.tls_crossing_only()) {
        //         save_obj("/tmp/tl_crossing_" + std::to_string(i) + ".obj", IndexedFaceSet<float, size_t>{e->triangles_});
        //         ++i;
        //     }
        // }
        // save_obj("/tmp/tl_tunnel_bdry.obj", IndexedFaceSet<float, size_t>{air_triangle_lists.tl_tunnel_bdry->triangles_});
        if (auto prefix = try_getenv("MESH_AROUND_PREFIX"); prefix.has_value()) {
            std::vector<CompressedScenePos> coords = string_to_vector(str_getenv("MESH_AROUND_POS"), safe_stocs);
            if (coords.size() != 2) {
                throw std::runtime_error("MESH_AROUND_POS does not have length 2");
            }
            {
                FixedArray<CompressedScenePos, 3> pos{ coords[0], coords[1], (CompressedScenePos)0.f };
                auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
                lerr() << std::setprecision(15) << "Saving mesh around " << pos << " | " << m.transform(funpack(pos));
            }
            for (CompressedScenePos r : string_to_vector(str_getenv("MESH_AROUND_RADIUSES"), safe_stocs)) {
                plot_mesh(                         
                    FixedArray<size_t, 2>{2000u, 2000u},    // image_size
                    1,                                      // line_thickness
                    4,                                      // point_size
                    get_triangles_around(                   // triangles
                        all_hole_triangles,
                        {coords[0], coords[1]},
                        r),
                    {},                                     // contour
                    {{coords[0], coords[1], (CompressedScenePos)0.f}},  // highlighted_nodes
                    {}                                      // crossed_nodes
                    ).T().reversed(0).save_to_file(*prefix + "_r_" + std::to_string(r) + ".png");
            }
        }
        // {
        //     std::list<const FixedArray<ColoredVertex, 3>*> tf;
        //     for (auto& t : hole_triangles) {
        //         tf.push_back(&t);
        //     }
        //     plot_mesh_svg("/tmp/plt.svg", 800, 800, tf, {}, {});
        // }
        steiner_points = removed_duplicates(steiner_points, false);  // false = verbose
        fg.update("Add street steiner points");
        add_street_steiner_points(
            steiner_points,
            ground_street_bvh,
            terrain_region_contours_bvh,
            bounding_info,
            config.scale,
            config.steiner_point_distances_road,
            config.steiner_point_distances_steiner,
            config.min_dist_to_terrain_region);
        // {
        //     std::list<const FixedArray<ColoredVertex, 3>*> tf;
        //     for (auto& t : osm_triangle_lists.tl_entrance.at(EntranceType::BRIDGE)->triangles_) {
        //         tf.push_back(&t);
        //     }
        //     std::list<FixedArray<float, 3>> highlighted_nodes;
        //     for (auto& si : steiner_points) {
        //         highlighted_nodes.push_back(si.position);
        //     }
        //     plot_mesh_svg("/tmp/plt.svg", 800, 800, tf, {}, highlighted_nodes);
        // }
        fg.update("Triangulate terrain");
        try {
            auto garden_margin = get_garden_margin(buildings, nodes, config.scale, config.max_wall_width);
            triangulate_terrain_or_ceilings(
                *tl_terrain_,
                bounding_info,
                steiner_points,
                map_outer_contour,
                {{TerrainType::STREET_HOLE, TerrainType::UNDEFINED, (CompressedScenePos)0.f, street_hole_triangles},
                 {TerrainType::BUILDING_HOLE, TerrainType::GRASS, config.building_grass_width, building_hole_triangles},
                 {TerrainType::OCEAN_GROUND, TerrainType::UNDEFINED, (CompressedScenePos)0.f, ocean_ground_triangles}},
                terrain_region_contours,
                config.scale,
                config.triangulation_scale,
                config.uv_scale_terrain,
                config.uv_period_terrain,
                (CompressedScenePos)0.f,
                NormalDirection::POSITIVE_Z,
                terrain_color,
                getenv_default("TERRAIN_CONTOUR_TRIANGLES_FILENAME", ""),
                getenv_default("TERRAIN_CONTOUR_FILENAME", ""),
                getenv_default("TERRAIN_TRIANGLE_FILENAME", ""),
                config.bounding_terrain_type,
                [&](const auto& c){
                    if (config.styles.empty()) {
                        throw std::runtime_error("No terrain styles given");
                    }
                    if (c.empty()) {
                        throw std::runtime_error("Contour is empty");
                        // return config.styles.front().default_terrain_type;
                    }
                    const OsmStyle* best_style = nullptr;
                    double best_distance2;
                    const auto& p = c.front();
                    for (const auto& v : config.styles) {
                        auto dist2 = sum(squared(p - v.bounding_sphere.center));
                        if (dist2 > squared(v.bounding_sphere.radius)) {
                            continue;
                        }
                        if ((best_style == nullptr) || (dist2 < best_distance2)) {
                            best_style = &v;
                            best_distance2 = dist2;
                        }
                    }
                    if (best_style == nullptr) {
                        throw PointException<CompressedScenePos, 2>(p, "Could not determine terrain style");
                    }
                    return best_style->default_terrain_type;
                },
                // Delete street holes because their untriangulated version is
                // used for terrain smoothing.
                { TerrainType::STREET_HOLE },
                config.contour_detection_strategy,
                garden_margin);
        } catch (const PointException<CompressedScenePos, 2>& e) {
            handle_point_exception2(e, "Could not triangulate terrain (TERRAIN_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const PointException<double, 2>& e) {
            handle_point_exception2(e, "Could not triangulate terrain (TERRAIN_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const p2t::PointException& e) {
            handle_point_exception(e, "Could not triangulate terrain (TERRAIN_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const EdgeException<CompressedScenePos>& e) {
            handle_edge_exception(e, "Could not triangulate terrain (TERRAIN_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const EdgeException<double>& e) {
            handle_edge_exception(e, "Could not triangulate terrain (TERRAIN_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const p2t::EdgeException& e) {
            handle_edge_exception(e, "Could not triangulate terrain (TERRAIN_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const TriangleException<CompressedScenePos>& e) {
            handle_triangle_exception(e, "Could not triangulate terrain (TERRAIN_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        }
        for (const WaysideResourceNamesVertex& ws : config.waysides_vertex) {
            fg.update("Add grass on Steiner-points");
            ResourceNameCycle rnc{ ws.resource_names };
            add_grass_on_steiner_points(
                *hri_.bri,
                rnc,
                StreetBvh2d{ osm_triangle_lists.no_trees_triangles() },
                air_bvh,
                steiner_points,
                config.scale,
                ws.min_dist,
                ws.max_dist);
        }
        // Note that ditch is in the group OsmTriangleLists::tls_terrain_nosmooth().
        draw_terrain_triangles(
            *(*osm_triangle_lists.tl_terrain)[config.ditch_terrain_type],
            osm_triangle_lists.ditch_triangles());
        // save_obj("/tmp/tl_terrain.obj", IndexedFaceSet<float, size_t>{tl_terrain_->triangles_});
    }
    if (config.remove_backfacing_triangles) {
        fg.update("Remove backfacing triangles");
        auto prefix = try_getenv("BACKFACING_TRIANGLES_PREFIX");
        size_t i = 0;
        for (auto& l : std::list{&osm_triangle_lists, &air_triangle_lists}) {
            delete_backfacing_triangles(
                l->tls_no_backfaces(),
                !prefix.has_value()
                    ? ""
                    : *prefix + std::to_string(i) + ".png");
            ++i;
        }
    }

    std::list<FixedArray<CompressedScenePos, 3>> map_outer_contour3;
    for (const auto& p : map_outer_contour) {
        map_outer_contour3.emplace_back(p(0), p(1), (CompressedScenePos)0.f);
    }

    try {
        fg.update("Apply heightmap and smoothen");
        apply_heightmap_and_smoothen(
            config,
            ground_street_bvh,
            air_bvh,
            node_height_bindings,
            vertex_height_bindings,
            nodes,
            ways,
            osm_bounds.normalized_points(),
            tls_wall_barriers,
            osm_triangle_lists,
            air_triangle_lists,
            VertexOutOfHeightMapBehavior::THROW,
            *hri_.bri,
            steiner_points,
            map_outer_contour3,
            street_rectangles,
            way_point_edge_descriptors);
    } catch (const PointException<CompressedScenePos, 2>& e) {
        handle_point_exception2(e, "Could not apply heightmap and smoothen. Forgot to set map outer contour?");
    } catch (const TriangleException<CompressedScenePos>& e) {
        handle_triangle_exception(e, "Could not apply heightmap and smoothen.");
    }

    std::map<OrderableFixedArray<CompressedScenePos, 2>, FixedArray<CompressedScenePos, 3>> displacements;
    if (!config.displacementmap.empty()) {
        fg.update("Apply displacement map");
        apply_displacement_map(
            displacements,
            ground_street_bvh,
            air_bvh,
            osm_triangle_lists.tls_smoothed(),
            vertex_height_bindings,
            StbImage1::load_from_file(config.displacementmap).to_float_grayscale().casted<double>(),
            config.displacementmap_min,
            config.displacementmap_uv_scale,
            config.displacementmap_distance_2_z_scale,
            config.scale);
    } else {
        auto lsts = osm_triangle_lists.tls_smoothed();
        for (const auto& l : lsts) {
            for (const auto& t : l->triangles) {
                for (const auto& v : t.flat_iterable()) {
                    auto v2 = OrderableFixedArray<CompressedScenePos, 2>(v.position(0), v.position(1));
                    if (auto it = displacements.try_emplace(v2, v.position); !it.second) {
                        if (any(v.position != it.first->second)) {
                            for (const auto& n_l : lsts) {
                                for (const auto& n_t : n_l->triangles) {
                                    for (const auto& n_v : n_t.flat_iterable()) {
                                        auto n_v2 = OrderableFixedArray<CompressedScenePos, 2>(n_v.position(0), n_v.position(1));
                                        if ((&n_v != &v) && (n_v2 == v2)) {
                                            throw std::runtime_error((std::stringstream() <<
                                                "Conflicting displacements (1): " <<
                                                it.first->second << " == " << n_v.position << " | " << v.position <<
                                                ". List 0: " << n_l->meta.name << ", list 1: " << l->meta.name).str());
                                        }
                                    }
                                }
                            }
                            verbose_abort("Conflicting displacements (1): internal error");
                        }
                    }
                }
            }
        }
    }

    if (config.with_buildings) {
        ColorCycle cc{ config.building_colors };
        fg.update("Draw building walls (facade)");
        draw_building_walls(
            tls_buildings,
            nullptr,            // Steiner points not required due to existence of ground triangles.
            displacements,
            config,
            Material{
                .reflection_map = config.window_reflection_map,
                .occluder_pass = ExternalRenderPassType::LIGHTMAP_BLACK_GLOBAL_STATIC,
                .aggregate_mode = (config.object_cluster_width == 0)
                    ? AggregateMode::SORTED_CONTINUOUSLY
                    : AggregateMode::NODE_OBJECT,
                .draw_distance_noperations = 1000},
            get_building_morphology[BuildingDetailType::COMBINED],
            buildings,
            nodes,
            config.scale,
            config.uv_scale_facade,
            config.max_wall_width,
            config.snap_building_length_ratio,
            config.snap_building_length_angle,
            config.extrusion_ambient_occlusion,
            config.height_colors,
            cc);
    }

    if (config.with_roofs && !buildings.empty()) {
        fg.update("Draw roofs");
        if (config.roof_texture.empty()) {
            throw std::runtime_error("with_roofs requires roof_texture");
        }
        if (config.roof_rail_texture.empty()) {
            throw std::runtime_error("with_roofs requires roof_rail_texture");
        }
        #ifndef WITHOUT_GRAPHICS
        auto& primary_rendering_resources = RenderingContextStack::primary_rendering_resources();
        #endif
        draw_roofs(
            tls_buildings,
            scene_node_resources,
            config.roof_model,
            displacements,
            Material{
                #ifndef WITHOUT_GRAPHICS
                .textures_color = { primary_rendering_resources.get_blend_map_texture(config.roof_texture) },
                #endif
                .occluder_pass = ExternalRenderPassType::LIGHTMAP_BLACK_GLOBAL_STATIC,
                .aggregate_mode = (config.object_cluster_width == 0)
                    ? AggregateMode::SORTED_CONTINUOUSLY
                    : AggregateMode::NODE_OBJECT,
                .shading = material_shading(RawShading::ROOF, config.shading_factors),
                .draw_distance_noperations = 1000}.compute_color_mode(),
            Material{
                #ifndef WITHOUT_GRAPHICS
                .textures_color = { primary_rendering_resources.get_blend_map_texture(config.roof_rail_texture) },
                #endif
                .occluder_pass = ExternalRenderPassType::LIGHTMAP_BLACK_GLOBAL_STATIC,
                .aggregate_mode = (config.object_cluster_width == 0)
                    ? AggregateMode::SORTED_CONTINUOUSLY
                    : AggregateMode::NODE_OBJECT,
                .shading = material_shading(RawShading::ROOF, config.shading_factors),
                .draw_distance_noperations = 1000}.compute_color_mode(),
            get_building_morphology,
            roof_color,
            buildings,
            nodes,
            config.scale,
            config.uv_scale_roof,
            config.max_wall_width);
    }
    if (config.with_ceilings && !tls_buildings.empty()) {
        fg.update("Draw ceilings");
        try {
            draw_ceilings(
                tls_buildings,
                displacements,
                config,
                buildings,
                get_building_morphology[BuildingDetailType::COMBINED],
                nodes,
                getenv_default("CEILING_CONTOUR_TRIANGLES_FILENAME", ""),
                getenv_default("CEILING_CONTOUR_FILENAME", ""),
                getenv_default("CEILING_TRIANGLE_FILENAME", ""),
                config.contour_detection_strategy);
        } catch (const PointException<CompressedScenePos, 2>& e) {
            handle_point_exception2(e, "Could not triangulate ceilings (CEILING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const p2t::PointException& e) {
            handle_point_exception(e, "Could not triangulate ceilings (CEILING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const EdgeException<CompressedScenePos>& e) {
            handle_edge_exception(e, "Could not triangulate ceilings (CEILING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const p2t::EdgeException& e) {
            handle_edge_exception(e, "Could not triangulate ceilings (CEILING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const TriangleException<CompressedScenePos>& e) {
            handle_triangle_exception(e, "Could not triangulate ceilings (CEILING_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        }
    }

    // save_obj("/tmp/tl_terrain1.obj", IndexedFaceSet<float, size_t>{tl_terrain_->triangles_});
    // {
    //     auto plot = [](const std::string& prefix, const OsmTriangleLists& lsts){
    //         for (const auto& l : lsts.tl_street.list()) {
    //             save_obj(
    //                 prefix + std::to_string((unsigned int)l.road_properties.type) + "-" + std::to_string(l.road_properties.nlanes) + ".obj",
    //                 IndexedFaceSet<float, size_t>{l.styled_road.triangle_list->triangles_});
    //         }
    //     };
    //     plot("/tmp/tl_street_ground", osm_triangle_lists);
    //     plot("/tmp/tl_street_air", air_triangle_lists);
    // }

    if (!air_triangle_lists.tl_tunnel_bdry->triangles.empty()) {
        // mesh_subtract(osm_triangle_lists.tl_terrain->triangles_, air_triangle_lists.tl_tunnel_bdry->triangles_);
        // osm_triangle_lists.tl_terrain->calculate_triangle_normals();
        // save_obj("/tmp/terrain.obj", IndexedFaceSet<float, size_t>{osm_triangle_lists.tl_terrain->triangles_});
        // save_obj("/tmp/tunnels.obj", IndexedFaceSet<float, size_t>{air_triangle_lists.tl_tunnel_bdry->triangles_});
    }
    // If extrude_air_curb_amount is not zero,
    // boundaries have to be calculated at the ends of
    // air and ground street.
    try {
        fg.update("Extrude curbs, walls, grass, water");
        if (config.extrude_air_curb_amount == (CompressedScenePos)0.) {
            // If "extrude_air_curb_amount" IS NAN,
            // insert the air triangle lists here.
            osm_triangle_lists.insert(air_triangle_lists);
        } else if (config.extrude_air_curb_amount != (CompressedScenePos)0.) {
            TriangleList<CompressedScenePos>::extrude(
                *air_triangle_lists.tl_street_curb[RoadType::STREET],
                {
                    config.curb_alpha != config.curb2_alpha
                        ? air_triangle_lists.tl_street_curb[RoadType::STREET]
                        : air_triangle_lists.tl_street_curb2[RoadType::STREET]
                },
                nullptr,
                nullptr,
                nullptr,
                nullptr,
                config.extrude_air_curb_amount * config.scale,
                config.scale,
                config.uv_scale_street.at(RoadType::STREET),
                config.uv_scale_street.at(RoadType::STREET),
                false,  // uvs_equal_lengths
                0.f);   // ambient_occlusion
            if (air_triangle_lists.tl_street_curb.contains(RoadType::PATH)) {
                TriangleList<CompressedScenePos>::extrude(
                    *air_triangle_lists.tl_street_curb[RoadType::PATH],
                    {
                        config.curb_alpha != config.curb2_alpha
                            ? air_triangle_lists.tl_street_curb[RoadType::PATH]
                            : air_triangle_lists.tl_street_curb2[RoadType::PATH]
                    },
                    nullptr,
                    nullptr,
                    nullptr,
                    nullptr,
                    config.extrude_air_curb_amount * config.scale,
                    config.scale,
                    config.uv_scale_street.at(RoadType::PATH),
                    config.uv_scale_street.at(RoadType::PATH),
                    false,  // uvs_equal_lengths
                    0.f);   // ambient_occlusion
            }
        }
        if (config.extrude_curb_amount != (CompressedScenePos)0.) {
            TriangleList<CompressedScenePos>::extrude(
                *osm_triangle_lists.tl_street_curb[RoadType::STREET],
                {
                    config.curb_alpha != config.curb2_alpha
                        ? osm_triangle_lists.tl_street_curb[RoadType::STREET]
                        : osm_triangle_lists.tl_street_curb2[RoadType::STREET]
                },
                nullptr,
                nullptr,
                nullptr,
                nullptr,
                config.extrude_curb_amount * config.scale,
                config.scale,
                1.f,
                config.uv_scale_street.at(RoadType::STREET),
                false,  // uvs_equal_lengths
                0.f);   // ambient_occlusion
            if (osm_triangle_lists.tl_street_curb.contains(RoadType::PATH)) {
                TriangleList<CompressedScenePos>::extrude(
                    *osm_triangle_lists.tl_street_curb[RoadType::PATH],
                    {
                        config.curb_alpha != config.curb2_alpha
                            ? osm_triangle_lists.tl_street_curb[RoadType::PATH]
                            : osm_triangle_lists.tl_street_curb2[RoadType::PATH]
                    },
                    nullptr,
                    nullptr,
                    nullptr,
                    nullptr,
                    config.extrude_curb_amount * config.scale,
                    config.scale,
                    1.f,
                    config.uv_scale_street.at(RoadType::PATH),
                    false,  // uvs_equal_lengths
                    0.f);   // ambient_occlusion
            }
        }
        if (config.extrude_wall_amount != (CompressedScenePos)0.) {
            TriangleList<CompressedScenePos>::extrude(
                *osm_triangle_lists.tl_street[RoadProperties{.type = RoadType::WALL, .nlanes = 1}].triangle_list,
                {osm_triangle_lists.tls_wall_wo_curb()},
                nullptr,
                nullptr,
                nullptr,
                nullptr,
                config.extrude_wall_amount * config.scale,
                config.scale,
                1.f,
                config.uv_scale_highway_wall,
                false,  // uvs_equal_lengths
                0.f);   // ambient_occlusion
        }
        if (config.extrude_air_curb_amount == (CompressedScenePos)0.) {
            raise_streets(
                osm_triangle_lists.tls_street_wo_curb(),
                osm_triangle_lists.tls_wo_subtraction_and_water(),
                config.scale,
                config.raise_streets_amount);
        } else {
            raise_streets(
                TriangleList<CompressedScenePos>::concatenated(
                    osm_triangle_lists.tls_street_wo_curb(),
                    air_triangle_lists.tls_street_wo_curb()),
                TriangleList<CompressedScenePos>::concatenated(
                    osm_triangle_lists.tls_wo_subtraction_and_water(),
                    air_triangle_lists.tls_wo_subtraction_and_water()),
                config.scale,
                config.raise_streets_amount);
        }
        if (config.extrude_grass_amount != (CompressedScenePos)0.) {
            TriangleList<CompressedScenePos>::extrude(
                *osm_triangle_lists.tl_terrain_extrusion[TerrainType::GRASS],
                {(*osm_triangle_lists.tl_terrain)[TerrainType::GRASS]},
                nullptr,
                nullptr,
                nullptr,
                nullptr,
                config.extrude_grass_amount * config.scale,
                config.scale,
                1.f,
                config.uv_scale_grass,
                true,   // uvs_equal_lengths
                0.f);   // ambient_occlusion
        }
        if ((config.extrude_elevated_grass_amount != (CompressedScenePos)0.) &&
            osm_triangle_lists.tl_terrain->contains(TerrainType::ELEVATED_GRASS))
        {
            TriangleList<CompressedScenePos>::extrude(
                *osm_triangle_lists.tl_terrain_extrusion[TerrainType::ELEVATED_GRASS_BASE],
                {(*osm_triangle_lists.tl_terrain)[TerrainType::ELEVATED_GRASS]},
                nullptr,
                nullptr,
                nullptr,
                nullptr,
                config.extrude_elevated_grass_amount * config.scale,
                config.scale,
                config.uv_scale_highway_wall,
                config.uv_scale_highway_wall,
                true,                                   // uvs_equal_lengths
                config.extrusion_ambient_occlusion);    // ambient_occlusion
        }
        if ((config.extrude_water_floor_amout != (CompressedScenePos)0.) &&
            osm_triangle_lists.tl_terrain->contains(TerrainType::WATER_FLOOR))
        {
            std::set<OrderableFixedArray<CompressedScenePos, 3>> vertices_not_to_connect;
            for (const auto& p : map_outer_contour3) {
                vertices_not_to_connect.insert(OrderableFixedArray<CompressedScenePos, 3>{ p });
            }
            TriangleList<CompressedScenePos>::extrude(
                *osm_triangle_lists.tl_terrain_extrusion[TerrainType::WATER_FLOOR_BASE],
                {(*osm_triangle_lists.tl_terrain)[TerrainType::WATER_FLOOR]},
                nullptr,
                nullptr,
                nullptr,
                &vertices_not_to_connect,
                config.extrude_water_floor_amout * config.scale,
                config.scale,
                config.uv_scale_highway_wall,
                config.uv_scale_highway_wall,
                true,   // uvs_equal_lengths
                0.);    // ambient_occlusion
        }
    } catch (const EdgeException<CompressedScenePos>& e) {
        handle_edge_exception(e, "Extrusion failed");
    } catch (const TriangleException<CompressedScenePos>& e) {
        handle_triangle_exception(e, "Extrusion failed");
    }
    std::set<OrderableFixedArray<CompressedScenePos, 3>> boundary_vertices;
    // Compute boundary vertices.
    if ((config.extrude_street_amount != (CompressedScenePos)0.) ||
        (config.extrude_air_support_amount != (CompressedScenePos)0.))
    {
        fg.update("Compute vertices for street and air support extrusion");
        std::set<OrderableFixedArray<CompressedScenePos, 3>> terrain_vertices;
        for (const auto& l : osm_triangle_lists.tl_terrain->map()) {
            for (const auto& t : l.second->triangles) {
                for (const auto& v : t.flat_iterable()) {
                    terrain_vertices.insert(make_orderable(v.position));
                }
            }
        }
        for (const auto& l : osm_triangle_lists.tls_street()) {
            for (const auto& t : l->triangles) {
                for (const auto& v : t.flat_iterable()) {
                    if (terrain_vertices.contains(make_orderable(v.position))) {
                        boundary_vertices.insert(make_orderable(v.position));
                    }
                }
            }
        }
    }
    if (config.extrude_street_amount != (CompressedScenePos)0.) {
        fg.update("Extrude streets");
        check_curb_validity(config.curb_alpha, config.curb2_alpha);
        if (!osm_triangle_lists.has_curb_or_curb2()) {  // "if (config.curb_alpha == 1)" not working for curbs from obj-models
            TriangleList<CompressedScenePos>::extrude(
                *osm_triangle_lists.tl_terrain_extrusion[config.ditch_terrain_type],
                osm_triangle_lists.tls_street_wo_curb(),
                rvalue_address(osm_triangle_lists.tls_street_wo_curb_follower()),
                nullptr,
                nullptr,
                nullptr,
                config.extrude_street_amount * config.scale,
                config.scale,
                1,
                config.uv_scale_terrain,
                false,  // uvs_equal_lengths
                0.f);   // ambient_occlusion
        } else {
            // for (auto& t : tl_curb_street->triangles_) {
            //     for (auto& v : t.flat_iterable()) {
            //         v.uv(0) *= 0.5 * uv_scale_terrain * (curb2_alpha - curb_alpha) * default_street_width;
            //     }
            // }
            // for (auto& t : tl_curb_path->triangles_) {
            //     for (auto& v : t.flat_iterable()) {
            //         v.uv(0) *= 0.5 * uv_scale_terrain * (curb2_alpha - curb_alpha) * default_street_width;
            //     }
            // }
            // TriangleList::extrude(
            //     {tl_street, tl_path, tl_street_crossing, tl_path_crossing},
            //     extrude_street_amount * scale,
            //     scale,
            //     1,
            //     uv_scale_terrain,
            //     *tl_curb_street);
            auto do_extrude = [&config, &boundary_vertices]
                (OsmTriangleLists& triangle_lists)
            {
                std::list<std::shared_ptr<TriangleList<CompressedScenePos>>> source_triangles{triangle_lists.tls_curb_and_curb2()};
                TriangleList<CompressedScenePos>::extrude(
                    *triangle_lists.tl_street_curb[RoadType::STREET],              // dest
                    triangle_lists.tls_street_wo_curb(),                           // triangle_lists
                    rvalue_address(triangle_lists.tls_street_wo_curb_follower()),  // follower_triangles
                    &source_triangles,                                             // source_triangles
                    &boundary_vertices,                                            // clamped_vertices
                    nullptr,                                                       // vertices_not_to_connect
                    config.extrude_street_amount * config.scale,                   // height
                    config.scale,                                                  // scale
                    1,                                                             // uv_scale_x
                    config.uv_scale_terrain,                                       // uv_scale_y
                    false,                                                         // uvs_equal_lengths
                    0.f);                                                          // ambient_occlusion
            };
            if (config.extrude_air_curb_amount == (CompressedScenePos)0.) {
                do_extrude(osm_triangle_lists);
            } else {
                do_extrude(osm_triangle_lists);
                do_extrude(air_triangle_lists);
            }
        }
    }
    {
        // Extrude air support and raise tunnel crossings.
        const auto& air_or_osm = (config.extrude_air_curb_amount == (CompressedScenePos)0.)
            ? osm_triangle_lists
            : air_triangle_lists;

        fg.update("Flip air-support normals");
        // Must be after "delete_backfacing_triangles".
        air_or_osm.tl_air_support->flip();
        air_or_osm.tl_tunnel_crossing->flip();
        // Raise tunnel crossings.
        for (auto& t : air_or_osm.tl_tunnel_crossing->triangles) {
            for (auto& v : t.flat_iterable()) {
                v.position(2) += (CompressedScenePos)(config.default_tunnel_pipe_height * config.scale);
            }
        }

        // save_obj("/tmp/tl_terrain0.obj", IndexedFaceSet<float, size_t>{tl_terrain_->triangles_});
        std::set<const FixedArray<ColoredVertex<CompressedScenePos>, 3>*> triangles_to_delete;
        for (const auto& t : air_or_osm.tl_air_support->triangles) {
            if (boundary_vertices.contains(make_orderable(t(0).position)) ||
                boundary_vertices.contains(make_orderable(t(1).position)) ||
                boundary_vertices.contains(make_orderable(t(2).position)))
            {
                triangles_to_delete.insert(&t);
            }
        }
        if (config.extrude_air_support_amount != (CompressedScenePos)0.) {
            TriangleList<CompressedScenePos>::extrude(
                *air_or_osm.tl_air_support,                                 // dest
                {air_or_osm.tl_air_support},                                // triangle_lists
                nullptr,                                                    // follower_triangles
                nullptr,                                                    // source_triangles
                &boundary_vertices,                                         // clamped_vertices
                nullptr,                                                    // vertices_not_to_connect
                config.extrude_air_support_amount * config.scale,           // height
                config.scale,                                               // scale
                1,                                                          // uv_scale_x
                config.uv_scale_terrain,                                    // uv_scale_y
                false,                                                      // uvs_equal_lengths
                0.f);                                                       // ambient_occlusion
            air_or_osm.tl_air_support->triangles.remove_if([&triangles_to_delete](const FixedArray<ColoredVertex<CompressedScenePos>, 3>& t){
                return triangles_to_delete.contains(&t);
            });
        }
    }
    if (config.extrude_air_curb_amount != (CompressedScenePos)0.) {
        fg.update("Insert air triangles lists");
        // If "extrude_air_curb_amount" is NOT NAN,
        // insert the air triangle lists here.
        for (auto& [type, list] : air_triangle_lists.tl_street_curb.map()) {
            air_triangle_lists.tl_air_street_curb[type]->triangles = std::move(list->triangles);
        }
        osm_triangle_lists.insert(air_triangle_lists);
    }

    if (config.water.has_value() && config.water->generate_tiles) {
        std::list<RegionWithMargin<WaterType, std::list<FixedArray<CompressedScenePos, 2>>>> water_contours =
            get_water_region_contours(nodes, ways);
        if (config.water->holes_from_terrain) {
            auto lst = osm_triangle_lists.tls_wo_subtraction_and_water();
            for (const auto& l : tls_buildings) {
                if (l->meta.morphology.center_distances2(1) == INFINITY) {
                    lst.push_back(l);
                }
            }
            try {
                find_coast_contours(
                    water_contours,
                    lst,
                    config.water->heights);
            } catch (const EdgeException<CompressedScenePos>& e) {
                if (auto fn = try_getenv("OSM_WATER_TERRAIN_FILENAME"); fn.has_value()) {
                    save_obj(*fn, lst, {}, {});
                    handle_edge_exception(e, "Could find coast contour, debug image saved");
                } else {
                    handle_edge_exception(e, "Could find coast contour, consider setting the \"OSM_WATER_TERRAIN_FILENAME\" variable");
                }
            }
        }
        std::list<SteinerPointInfo> water_steiner_points;
        if (all(config.water->cell_size != (CompressedScenePos)0.f)) {
            add_water_steiner_points(
                water_steiner_points,
                water_contours,
                config.water->aabb,
                config.water->cell_size,
                config.water->yangle,
                config.water->duplicate_distance,
                config.water->heights(1));
        }
        fg.update("Triangulate water");
        try {
            triangulate_water(
                osm_triangle_lists.tl_water,
                BoundingInfo{
                    config.water->aabb,
                    (CompressedScenePos)100.f,
                    (CompressedScenePos)500.f},
                water_steiner_points,
                {},                     // bounding_contour
                {},                     // hole_triangles
                water_contours,
                config.scale,
                config.triangulation_scale,
                1 / 100.f,              // uv_scale
                1.f,                    // uv_period
                config.water->heights(1),
                terrain_color,
                getenv_default("WATER_CONTOUR_TRIANGLES_FILENAME", ""),
                getenv_default("WATER_CONTOUR_FILENAME", ""),
                getenv_default("WATER_TRIANGLE_FILENAME", ""),
                WaterType::UNDEFINED,
                WaterType::UNDEFINED,
                config.contour_detection_strategy);
        } catch (const PointException<CompressedScenePos, 2>& e) {
            handle_point_exception2(e, "Could not triangulate water (WATER_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const p2t::PointException& e) {
            handle_point_exception(e, "Could not triangulate water (WATER_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const EdgeException<CompressedScenePos>& e) {
            handle_edge_exception(e, "Could not triangulate water (WATER_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const EdgeException<double>& e) {
            handle_edge_exception(e, "Could not triangulate water (WATER_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const p2t::EdgeException& e) {
            handle_edge_exception(e, "Could not triangulate water (WATER_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        } catch (const TriangleException<CompressedScenePos>& e) {
            handle_triangle_exception(e, "Could not triangulate water (WATER_{CONTOUR_TRIANGLES|CONTOUR|TRIANGLE}_FILENAME environment variables for debugging)");
        }
        if (config.water->coast.width != (CompressedScenePos)0.f) {
            set_water_alpha(
                osm_triangle_lists.tl_water,
                water_contours,
                (CompressedScenePos)(3. * std::sqrt(sum(squared(config.water->cell_size)))),
                config.water->coast.width);
        }
    }

    std::unique_ptr<GroundBvh> ground_bvh;
    {
        fg.update("Compute ground BVH");
        auto ground_bvh_triangles = osm_triangle_lists.tls_ground_bvh();
        if (config.with_terrain) {
            if (!config.base_osm_map_resource->empty()) {
                throw std::runtime_error("Terrain already set, cannot inherit from base OSM map");
            }
            ground_bvh = std::make_unique<GroundBvh>(ground_bvh_triangles);
        } else {
            if (config.base_osm_map_resource->empty()) {
                throw std::runtime_error("Base OSM map resource not set");
            }
            ground_bvh = std::make_unique<GroundBvh>(scene_node_resources.get_arrays(
                config.base_osm_map_resource,
                ColoredVertexArrayFilter{.included_tags = PhysicsMaterial::ATTR_COLLIDE})->dcvas);
        }
        if (!config.racing_line_playback.empty()) {
            generate_racing_line_playback(
                config.racing_line_track,
                config.racing_line_playback,
                normalization_matrix_,
                get_geographic_mapping(TransformationMatrix<double, double, 3>::identity()),
                *ground_bvh,
                file_storage_type);
        }
        fg.update("Add models to model nodes");
        try {
            add_models_to_model_nodes(
                *hri_.bri,
                *ground_bvh,
                scene_node_resources,
                nodes,
                ways,
                config.game_level);
        } catch (const TriangleException<CompressedScenePos>& e) {
            if (auto prefix = try_getenv("EXCEPT_MESH_AROUND_PREFIX"); prefix.has_value()) {
                auto coords = (e.a + e.b + e.c) / 3;
                {
                    FixedArray<CompressedScenePos, 3> pos{ coords(0), coords(1), (CompressedScenePos)0.f };
                    auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
                    lerr() << std::setprecision(15) << "Saving mesh around " << pos << " | " << m.transform(funpack(pos));
                }
                for (CompressedScenePos r : string_to_vector(getenv_default("EXCEPT_MESH_AROUND_RADIUSES", "0.05 0.2 0.5"), safe_stocs)) {
                    plot_mesh(
                        FixedArray<size_t, 2>{ 2000u, 2000u },  // image_size
                        1,                                      // line_thickness
                        4,                                      // point_size
                        get_triangles_around(                   // triangles
                            ground_bvh_triangles,
                            { coords(0), coords(1) },
                            r),
                        {},                                     // contour
                        {                                       // highlighted_nodes
                            {e.a(0), e.a(1), (CompressedScenePos)0.f},
                            {e.b(0), e.b(1), (CompressedScenePos)0.f},
                            {e.c(0), e.c(1), (CompressedScenePos)0.f}
                        },
                        {}                                      // crossed_nodes
                    ).T().reversed(0).save_to_file(*prefix + "_r_" + std::to_string(r) + ".png");
                }
                handle_triangle_exception(e, "add models failed, debug image saved");
            } else {
                handle_triangle_exception(e, "add models failed, consider setting the 'EXCEPT_MESH_AROUND_PREFIX' environment variable");
            }
        }
    }

    if (!config.bridge_pier_model->empty()) {
        fg.update("Add bridge piers");
        if (config.bridge_pier_textures.empty()) {
            throw std::runtime_error("Bridge pier texture not set");
        }
        TextureExpression<BlendMapTexture> textures_color;
        #ifndef WITHOUT_GRAPHICS
        textures_color.reserve(config.bridge_pier_textures.size());
        auto& primary_rendering_resources = RenderingContextStack::primary_rendering_resources();
        for (const auto& t : config.bridge_pier_textures) {
            BlendMapTexture bt = primary_rendering_resources.get_blend_map_texture(t);
            textures_color.push_back(bt);
        }
        #endif
        try {
            add_bridge_piers(
                tls_bridge_piers,
                Material{
                    .textures_color = std::move(textures_color),
                    .occluder_pass = ExternalRenderPassType::LIGHTMAP_BLACK_LOCAL_INSTANCES,
                    .aggregate_mode = AggregateMode::NODE_GRID_TRIANGLES,
                    .shading = material_shading(PhysicsMaterial::SURFACE_BASE_STONE, config.shading_factors),
                    .draw_distance_noperations = 1000}.compute_color_mode(),
                Morphology{
                    .physics_material = BASE_VISIBLE_TERRAIN_MATERIAL,
                    .triangle_cluster_width = config.medium_triangle_cluster_width
                },
                config.bridge_pier_radius,
                scene_node_resources,
                config.bridge_pier_model,
                *ground_bvh,
                nodes,
                ways);
        } catch (const TriangleException<CompressedScenePos>& e) {
            handle_triangle_exception(e, "add bridge piers failed");
        } catch (const TriangleException<ScenePos>& e) {
            handle_triangle_exception(e, "add bridge piers failed");
        }
    }

    if (config.with_tree_nodes && !config.tree_resource_names.empty()) {
        ResourceNameCycle rnc{ config.tree_resource_names };
        fg.update("Add trees to tree-nodes");
        add_trees_to_tree_nodes(
            *hri_.bri,
            // steiner_points,
            rnc,
            config.min_dist_to_road,
            all_holes_bvh,
            *ground_bvh,
            nodes,
            config.scale);
    }

    if (!config.generic_aeroway_navigation_aid_resource_names.empty()) {
        ResourceNameCycle generic_rnc{ config.generic_aeroway_navigation_aid_resource_names };
        std::map<std::string, ResourceNameCycle> colored_rnc;
        for (const auto& [c, r] : config.colored_aeroway_navigation_aid_resource_names) {
            if (!colored_rnc.try_emplace(c, r).second) {
                verbose_abort("Unexpected error in colored_rnc.try_emplace");
            }
        }
        fg.update("Add airport navigation aids");
        add_navigation_aids_to_nodes(
            *hri_.bri,
            // steiner_points,
            generic_rnc,
            colored_rnc,
            NAN, // min_dist_to_road
            all_holes_bvh,
            *ground_bvh,
            nodes,
            config.scale);
    }

    if (!config.zonemap.empty()) {
        ResourceNameCycle rnc{ config.zone_resource_names };
        auto im = stb_load8(config.zonemap, FlipMode::VERTICAL);
        if (im.nrChannels != 1) {
            throw std::runtime_error("zonemap does not have 1 channel");
        }
        auto imf = gaussian_filter_NWE(
            stb_image_2_array(im)[0].casted<float>() / 255.f,
            1.f,                // sigma
            NAN,                // boundary
            4.f,                // truncate
            FilterExtension::PERIODIC);
        auto zonemap = 1.f - 2.f * abs(imf - 0.5f);
        fg.update("Add trees to zonemap");
        if (std::isnan(config.zonemap_width) || std::isnan(config.zonemap_height)) {
            throw std::runtime_error("zonemap width or height not set");
        }
        if (!config.water.has_value()) {
            throw std::runtime_error("Zonemap requires water height");
        }
        add_trees_to_zonemap(
            *hri_.bri,
            rnc,
            bounding_info,
            config.min_dist_to_road,
            all_holes_bvh,
            *ground_bvh,
            zonemap.casted<double>(),
            config.zonemap_width,
            config.zonemap_height,
            config.zonemap_multiplier,
            config.zonemap_jitter,
            config.zonemap_step_size,
            config.scale,
            config.water->heights(1));
    }

    if ((config.forest_outline_tree_distance != INFINITY) &&
        !config.tree_resource_names.empty())
    {
        ResourceNameCycle rnc{config.tree_resource_names};
        fg.update("Add trees to forest outlines");
        add_trees_to_forest_outlines(
            *hri_.bri,
            // steiner_points,
            rnc,
            config.min_dist_to_road,
            all_holes_bvh,
            *ground_bvh,
            nodes,
            ways,
            config.forest_outline_tree_distance,
            config.forest_outline_tree_inwards_distance,
            config.scale);
    }
    if ((config.parking_cars_distance != INFINITY) &&
        !config.parking_cars_resource_names.empty())
    {
        ResourceNameCycle rnc{config.parking_cars_resource_names};
        fg.update("Add cars to parking aisles");
        add_cars_to_parking_aisles(
            *hri_.bri,
            // steiner_points,
            rnc,
            NAN,    // min_dist_to_road
            all_holes_bvh,
            *ground_bvh,
            nodes,
            ways,
            config.parking_cars_distance,
            config.parking_cars_inwards_distance,
            config.scale);
    }
    for (const auto& [i, ws] : enumerate(config.waysides_surface)) {
        fg.update("Draw waysides (" + std::to_string(i) + ')');
        draw_waysides(
            *hri_.bri,
            street_hole_triangles,
            *ground_bvh,
            entrance_bvh,
            config.scale,
            ws,
            config.contour_detection_strategy);
    }
    for (const auto& [i, ws] : enumerate(config.buildingsides_surface)) {
        fg.update("Draw buildingsides (" + std::to_string(i) + ')');
        draw_waysides(
            *hri_.bri,
            building_hole_triangles,
            *ground_bvh,
            entrance_bvh,
            config.scale,
            ws,
            config.contour_detection_strategy);
    }

    // for (auto& l : tls_ground) {
    //     colorize_height_map(l->triangles_);
    // }

    if (!config.grass_resource_names.empty() && (config.much_grass_distance != INFINITY)) {
        ResourceNameCycle rnc{ config.grass_resource_names };
        fg.update("Add grass inside triangles");
        add_grass_inside_triangles(
            *hri_.bri,
            rnc,
            *(*tl_terrain_)[TerrainType::GRASS],
            config.scale,
            CompressedScenePos::from_float_safe(config.much_grass_distance));
    }
    fg.update("Calculate spawn points");
    calculate_street_spawn_points(
        spawn_points_,
        street_rectangles,
        config.scale,
        config.driving_direction);
    // if (false) {
    //     resource_instance_positions_.clear();
    //     for (const auto& p : spawn_points_) {
    //         resource_instance_positions_["grass12y"].push_back(ResourceInstanceDescriptor{.position = p.position});
    //     }
    //     for (const auto& p : osm_triangle_lists.tls_street()) {
    //         for (const auto& t : p->triangles_) {
    //             for (const auto& v : t.flat_iterable()) {
    //                 auto it = node_height_bindings.find(OrderableFixedArray<float, 2>{v.position(0), v.position(1)});
    //                 if (it != node_height_bindings.end()) {
    //                     if (it->second == "1792772911") {  // node 1792772911 4002287619
    //                         resource_instance_positions_["grass12y"].push_back(ResourceInstanceDescriptor{.position = v.position});
    //                     }
    //                 }
    //             }
    //         }
    //     }
    // }

    street_bvh_3d_ = std::make_unique<StreetBvh3d>();
    for (const auto& lst : osm_triangle_lists.tls_no_grass()) {
        for (const auto& t : lst->triangles) {
            FixedArray<CompressedScenePos, 3, 3> tri{
                t(0).position,
                t(1).position,
                t(2).position};
            street_bvh_3d_->bvh.insert(AxisAlignedBoundingBox<CompressedScenePos, 3>::from_points(tri), tri);
        }
    }

    fg.update("Calculate normals");
    // Normals are invalid after "apply_heightmap"
    for (auto& l2 : osm_triangle_lists.tls_wo_subtraction_and_water()) {
        l2->calculate_triangle_normals();
    }

    // save_obj("/tmp/tl_terrain_final.obj", IndexedFaceSet<float, size_t>{osm_triangle_lists.tl_terrain->triangles_});
    // save_obj("/tmp/tl_tunnel_pipe_final.obj", IndexedFaceSet<float, size_t>{osm_triangle_lists.tl_tunnel_pipe->triangles_});
    // save_obj("/tmp/tl_street_final.obj", IndexedFaceSet<float, size_t>{osm_triangle_lists.tl_street->triangles_});

    if (!config.street_bumps_central_resource_names.empty() ||
        !config.street_bumps_endpoint0_resource_names.empty() ||
        !config.street_bumps_endpoint1_resource_names.empty())
    {
        fg.update("Draw bumps");
        draw_into_street_rectangles(osm_triangle_lists.tl_street, street_rectangles, scene_node_resources, config.bump_height, config.scale);
    }

    if (config.with_terrain) {
        for (const auto& [road_type, blend] : config.blend_street) {
            if (blend) {
                draw_terrain_triangles(
                    *osm_triangle_lists.tl_terrain_visuals[config.ditch_terrain_type],
                    osm_triangle_lists.street_triangles(road_type));
            }
        }
    }
    for (const auto& [visual_road_type, visual_e] : osm_triangle_lists.tl_street_mud_visuals.map()) {
        for (const auto& [physics_road_type, physics_e] : osm_triangle_lists.tl_street.list()) {
            if (physics_road_type.type != visual_road_type) {
                continue;
            }
            visual_e->triangles.insert(
                visual_e->triangles.end(),
                physics_e.triangle_list->triangles.begin(),
                physics_e.triangle_list->triangles.end());
        }
    }
    if (osm_triangle_lists.tl_street_mud_visuals.contains(RoadType::STREET)) {
        tl_mud_street_visuals_ = osm_triangle_lists.tl_street_mud_visuals[RoadType::STREET];
    }
    if (osm_triangle_lists.tl_street_mud_visuals.contains(RoadType::PATH)) {
        tl_mud_path_visuals_ = osm_triangle_lists.tl_street_mud_visuals[RoadType::PATH];
    }

    try {
        TriangleList<CompressedScenePos>::convert_triangle_to_vertex_normals(osm_triangle_lists.tls_with_vertex_normals());
        TriangleList<CompressedScenePos>::ambient_occlusion_by_curvature(osm_triangle_lists.tls_with_vertex_normals(), config.laplace_ambient_occlusion);
        TriangleList<CompressedScenePos>::convert_triangle_to_vertex_normals(tls_wall_barriers);
    } catch (const TriangleException<CompressedScenePos>& e) {
        handle_triangle_exception(e, "Error processing triangle");
    }

    std::list<std::shared_ptr<TriangleList<CompressedScenePos>>> tls_all;
    tls_all = osm_triangle_lists.tls_wo_subtraction_w_water();
    for (const auto& l : tls_buildings) {
        if (l->triangles.empty()) {
            throw std::runtime_error("Building \"" + l->meta.name.full_name() + "\" has no triangles");
        }
        buildings_.emplace_back(l->triangle_array());
    }
    for (const auto& l : std::list<const std::list<std::shared_ptr<TriangleList<CompressedScenePos>>>*>{
            &tls_all,
            &tls_wall_barriers,
            &tls_bridge_piers })
    {
        for (const auto& l2 : *l) {
            if (!l2->triangles.empty()) {
                auto cva = l2->triangle_array();
                modulo_uv(*cva);
                hri_.acvas->dcvas.push_back(cva);
            }
        }
    }
    std::list<BuildingRelation> spawn_lines = [&](){
        fg.update("Calculate spawn-lines");
        FacadeTextureCycle ftc({});
        return get_buildings_or_wall_barriers(
            BuildingType::SPAWN_LINE,
            {},         // nodes
            ways,       // ways
            {},         // relations
            NAN,        // scale,
            NAN,        // max_wall_width,
            0,          // building_bottom
            0,          // default_building_top
            false,      // default_snap_height
            NAN,        // socle_height
            NAN,        // uv_scale_facade
            {},         // socle_textures
            INFINITY,   // default_roof_9_2_max_building_height
            nullptr,    // default_roof_9_2
            ftc,        // entrance_ftc
            ftc,        // middle_ftc
            VerticalSubdivision::NONE);
    }();
    auto split_grass = [this, &ground_street_bvh, &fg](
        TerrainType source_terrain_type,
        TerrainType target_terrain_type,
        const TerrainStyleDistancesToBdry& target_terrain_distances_to_bdry)
    {
        if (target_terrain_distances_to_bdry.is_active) {
            if (auto tit = tl_terrain_->map().find(source_terrain_type); tit != tl_terrain_->map().end())
            {
                fg.update(
                    "Extract " + terrain_type_to_string(target_terrain_type) +
                    " from " + terrain_type_to_string(source_terrain_type));
                CompressedScenePos max_dist = (CompressedScenePos)(target_terrain_distances_to_bdry.max_distance_to_bdry * scale_);
                tl_terrain_->insert(target_terrain_type, std::make_shared<TriangleList<CompressedScenePos>>(
                    terrain_type_to_string(target_terrain_type) + "_autogen",
                    tit->second->meta.material,
                    tit->second->meta.morphology,
                    ModifierBacklog{}));
                auto& wayside_grass = *(*tl_terrain_)[target_terrain_type];
                tit->second->triangles.remove_if([&ground_street_bvh, &max_dist, &wayside_grass](const FixedArray<ColoredVertex<CompressedScenePos>, 3>& tri){
                    for (const auto& v : tri.flat_iterable()) {
                        if (ground_street_bvh.has_neighbor(
                            FixedArray<CompressedScenePos, 2>{
                                v.position(0),
                                v.position(1)},
                            max_dist))
                        {
                            wayside_grass.triangles.emplace_back(tri);
                            return true;
                        }
                    }
                    return false;
                });
            }
        }
    };
    // Extract wayside2_grass triangles from grass triangles
    split_grass(TerrainType::GRASS, TerrainType::WAYSIDE2_GRASS, terrain_styles_.near_wayside2_grass_terrain_style.distances_to_bdry());
    // Extract wayside1_grass triangles from wayside2_grass triangles
    split_grass(TerrainType::WAYSIDE2_GRASS, TerrainType::WAYSIDE1_GRASS, terrain_styles_.near_wayside1_grass_terrain_style.distances_to_bdry());
    {
        CollidableTriangleSampler cts{terrain_styles_, scale_, UpAxis::Z};
        fg.update("Add near hitboxes");
        cts.add_near_hitboxes(terrain_triangles(), street_bvh().bvh, hri_);
        fg.update("Add far instances");
        cts.add_far_hitboxes(terrain_triangles(), street_bvh().bvh, hri_);
    }
    tls_no_grass_ = osm_triangle_lists.tls_no_grass();
    fg.update("Save obj files if requested");
    save_to_obj_file_if_requested(debug_prefix);
    save_bad_triangles_to_obj_file_if_requested(debug_prefix);
    fg.update("Navigation");
    {
        FunctionGuard fgw{ "Calculate waypoints" };
        std::list<TerrainWayPoints> terrain_way_point_lines = get_terrain_way_points(ways);
        try {
            if (config.with_street_way_points) {
                calculate_waypoint_adjacency(
                    way_points_[JoinedWayPointSandbox::STREET],
                    {},
                    WayPointsClass::NONE,
                    way_point_edge_descriptors[WayPointSandbox::STREET],
                    nodes,
                    *ground_bvh,
                    nullptr,        // to_meters
                    nullptr,        // sample_solo_mesh
                    config.scale,
                    config.waypoint_merge_radius,
                    config.waypoint_error_radius,
                    config.waypoint_distance);
            }
            if (config.with_sidewalk_way_points) {
                calculate_waypoint_adjacency(
                    way_points_[JoinedWayPointSandbox::SIDEWALK],
                    {},
                    WayPointsClass::NONE,
                    way_point_edge_descriptors[WayPointSandbox::SIDEWALK],
                    nodes,
                    *ground_bvh,
                    nullptr,        // to_meters
                    nullptr,        // sample_solo_mesh
                    config.scale,
                    config.waypoint_merge_radius,
                    config.waypoint_error_radius,
                    config.waypoint_distance);
            }
            if (!terrain_way_point_lines.empty() ||
                !way_point_edge_descriptors[WayPointSandbox::EXPLICIT_GROUND].empty() ||
                !spawn_lines.empty())
            {
                if (!config.refine_explicit_waypoints) {
                    calculate_waypoint_adjacency(
                        way_points_[JoinedWayPointSandbox::EXPLICIT_GROUND],
                        terrain_way_point_lines,
                        WayPointsClass::GROUND,
                        way_point_edge_descriptors[WayPointSandbox::EXPLICIT_GROUND],
                        nodes,
                        *ground_bvh,
                        nullptr,        // to_meters
                        nullptr,        // sample_solo_mesh
                        config.scale,
                        config.waypoint_merge_radius,
                        config.waypoint_error_radius,
                        config.waypoint_distance);
                    calculate_waypoint_adjacency(
                        way_points_[JoinedWayPointSandbox::RUNWAY_OR_TAXIWAY_OR_AIRWAY],
                        terrain_way_point_lines,
                        WayPointsClass::AIRWAY,
                        way_point_edge_descriptors[WayPointSandbox::RUNWAY_OR_TAXIWAY],
                        nodes,
                        *ground_bvh,
                        nullptr,        // to_meters
                        nullptr,        // sample_solo_mesh
                        config.scale,
                        config.waypoint_merge_radius,
                        config.waypoint_error_radius,
                        config.waypoint_distance);
                    calculate_terrain_spawn_points(
                        spawn_points_,
                        spawn_lines,
                        nodes,
                        *ground_bvh,
                        nullptr,        // to_meters
                        nullptr);       // sample_solo_mesh
                } else {
                    auto filter = ColoredVertexArrayFilter{
                        .included_tags = PhysicsMaterial::ATTR_COLLIDE,
                        .excluded_tags = PhysicsMaterial::ATTR_LIQUID
                    };
                    auto navigation_acvas = config.navmesh_resource->empty()
                        ? get_arrays(filter)
                        : scene_node_resources.get_arrays(config.navmesh_resource, filter);
                    auto navigation_dcvas = navigation_acvas
                        ->triangulate(RectangleTriangulationMode::DELAUNAY, DelaunayErrorBehavior::THROW)
                        ->dcvas;
                    // Apply the inverse rotation that is applied to the hitboxes,
                    // and divide by scale as opposed to multiplying.
                    auto rotation = tait_bryan_angles_2_matrix<float>({ -90.f * degrees, 0.f, 0.f });
                    std::list<FixedArray<ColoredVertex<float>, 3>> triangles;
                    for (const auto& cvas : navigation_dcvas) {
                        for (const auto& t : cvas->triangles) {
                            triangles.push_back(FixedArray<ColoredVertex<float>, 3>{
                                t(0).casted<float>().rotated(rotation).scaled(1.f / (float)scale_),
                                t(1).casted<float>().rotated(rotation).scaled(1.f / (float)scale_),
                                t(2).casted<float>().rotated(rotation).scaled(1.f / (float)scale_)});
                        }
                    }
                    IndexedFaceSet<float, float, size_t> indexed_face_set{ triangles };
                    if (auto nm = try_getenv("OSM_NAVMESH_FILENAME"); nm.has_value()) {
                        save_obj(*nm, indexed_face_set, nullptr);
                    }
                    fgw.update("Calculate navmesh");
                    NavigationMeshBuilder nmb{
                        indexed_face_set,
                        NavigationMeshConfig{
                            .cell_size = 1.f,
                            .agent_radius = config.agent_radius}};
                    auto scaled_rotation = rotation.casted<double>() / scale_;
                    auto itm = inv(scaled_rotation);
                    if (!itm.has_value()) {
                        throw std::runtime_error("Could not compute inverse to_meters mapping");
                    }
                    Bijection<FixedArray<double, 3, 3>> to_meters{ scaled_rotation, *itm };
                    calculate_waypoint_adjacency(
                        way_points_[JoinedWayPointSandbox::EXPLICIT_GROUND],
                        terrain_way_point_lines,
                        WayPointsClass::GROUND,
                        way_point_edge_descriptors[WayPointSandbox::EXPLICIT_GROUND],
                        nodes,
                        *ground_bvh,
                        &to_meters,
                        &nmb.ssm,
                        config.scale,
                        config.waypoint_merge_radius,
                        config.waypoint_error_radius,
                        config.waypoint_distance);
                    calculate_waypoint_adjacency(
                        way_points_[JoinedWayPointSandbox::RUNWAY_OR_TAXIWAY_OR_AIRWAY],
                        terrain_way_point_lines,
                        WayPointsClass::AIRWAY,
                        way_point_edge_descriptors[WayPointSandbox::RUNWAY_OR_TAXIWAY],
                        nodes,
                        *ground_bvh,
                        &to_meters,
                        &nmb.ssm,
                        config.scale,
                        config.waypoint_merge_radius,
                        config.waypoint_error_radius,
                        config.waypoint_distance);
                    fgw.update("Calculate terrain spawn-lines");
                    calculate_terrain_spawn_points(
                        spawn_points_,
                        spawn_lines,
                        nodes,
                        *ground_bvh,
                        &to_meters,
                        &nmb.ssm);
                }
            }
        } catch (const PointException<CompressedScenePos, 2>& e) {
            handle_point_exception2(e, "Could not calculate waypoint adjacency");
        } catch (const PointException<CompressedScenePos, 3>& e) {
            handle_point_exception3(e, "Could not calculate waypoint adjacency");
        } catch (const TriangleException<CompressedScenePos>& e) {
            handle_triangle_exception(e, "Could not calculate waypoint adjacency");
        } catch (const EdgeException<CompressedScenePos>& e) {
            handle_edge_exception(e, "Could not calculate waypoint adjacency");
        }
    }
    fg.update("Print waypoints if requested");
    print_waypoints_if_requested(debug_prefix);
    // colorize_triangles_by_physics_material(hri_.acvas->dcvas);
}

OsmMapResource::OsmMapResource(
    SceneNodeResources& scene_node_resources,
    const std::string& level_filename,
    const std::string& debug_prefix)
    : ISceneNodeResource{"OsmMapResource"}
    , hri_{ scene_node_resources, { NAN, NAN, NAN }, NAN }
    , scene_node_resources_{ scene_node_resources }
    , normalization_matrix_{ uninitialized }
    , triangulation_normalization_matrix_{ uninitialized }
    , terrain_styles_{}
{
    MALLOC_GUARD(malloc_guard, "OsmMapResource ctor, with cache");

    FunctionGuard fg{ "OSM map resource" };

    fg.update("Load OSM resource from cache");
    auto ifstr = create_ifstream(level_filename, std::ios::binary);
    if (ifstr->fail()) {
        throw std::runtime_error("Could not open input OSM-map binary file for read: \"" + level_filename + '"');
    }
    {
        SerializationContextRead ctx;
        BinaryBitwiseWordsReader reader{*ifstr, &ctx, IoVerbosity::SILENT};
        ReadingArchive iarchive{reader, "osm map"};
        iarchive(*this);
    }
    if (ifstr->fail()) {
        throw std::runtime_error("Could not read from file \"" + level_filename + '"');
    }
    print_waypoints_if_requested(debug_prefix);
    save_to_obj_file_if_requested(debug_prefix);
    save_bad_triangles_to_obj_file_if_requested(debug_prefix);
}

const StreetBvh3d& OsmMapResource::street_bvh() const {
    if (street_bvh_3d_ == nullptr) {
        throw std::runtime_error("3D street BVH not set");
    }
    return *street_bvh_3d_;
}

void OsmMapResource::save_to_file(
    const std::string& filename,
    FileStorageType file_storage_type) const
{
    auto ofstr = create_ofstream(filename, std::ios::binary, file_storage_type);
    if (ofstr->fail()) {
        throw std::runtime_error("Could not open output OSM-map binary file for write: \"" + filename + '"');
    }
    {
        SerializationContextWrite ctx;
        BinaryBitwiseWordsWriter writer{*ofstr, &ctx};
        WritingArchive oarchive{writer, "osm map"};
        oarchive(*this);
    }
    ofstr->flush();
    if (ofstr->fail()) {
        throw std::runtime_error("Could not write to file \"" + filename + '"');
    }
}

void OsmMapResource::save_to_obj_file(
    const std::string& prefix,
    const TransformationMatrix<float, double, 3>* tm) const
{
#ifdef WITHOUT_GRAPHICS
    throw std::runtime_error("OsmMapResource::save_to_obj_file requires graphics");
#else
    auto filename = prefix + "_osm_map.obj";
    auto& primary_rendering_resources = RenderingContextStack::primary_rendering_resources();
    std::map<ColormapWithModifiers, std::string> autogen_textures;
    auto get_filename = [&](const ColormapWithModifiers& color, TextureRole role) -> std::string {
        if (color.filename.empty()) {
            return "";
        }
        auto it = autogen_textures.find(color);
        if (it == autogen_textures.end()) {
            std::string result = primary_rendering_resources.get_texture_filename(
                color,
                role,
                filename + ".tex." + std::to_string(autogen_textures.size()) + ".png");
            autogen_textures.insert({ color, result });
            return result;
        } else {
            return it->second;
        }
    };
    std::list<std::shared_ptr<ColoredVertexArray<CompressedScenePos>>> mdcvas;
    if (tm == nullptr) {
        mdcvas = hri_.acvas->dcvas;
    } else {
        for (const auto& l : hri_.acvas->dcvas) {
            mdcvas.push_back(l->transformed<CompressedScenePos>(*tm, ""));
        }
    }
    save_obj(
        filename,
        mdcvas,     // get_physics_arrays()->cvas
        {},         // material_name
        [&](const Material& m){
            ObjMaterial result{
                .ambient = m.shading.ambient,
                .diffuse = m.shading.diffuse,
                .specular = m.shading.specular};
            if (!m.textures_color.empty()) {
                const auto& desc = m.textures_color[0].texture_descriptor;
                result.diffuse_texture = get_filename(desc.color, TextureRole::COLOR_FROM_DB);
                result.bump_texture = get_filename(desc.normal, TextureRole::NORMAL);
                result.has_alpha_texture = any(desc.color.color_mode & ColorMode::RGBA);
            }
            return result;
        });
#endif
}

void OsmMapResource::save_bad_triangles_to_obj_file(const std::string& filename) const {
    TriangleList<CompressedScenePos> bad_triangles{
        "bad_trinalges",
        Material{
            .shading{
                .ambient = {1.f, 0.f, 0.f},
                .diffuse = {1.f, 0.f, 0.f},
                .specular = {1.f, 0.f, 0.f}}},
        Morphology{ .physics_material = PhysicsMaterial::NONE },
        ModifierBacklog{} };
    for (const auto& l : hri_.acvas->dcvas) {
        for (const auto& t : l->triangles) {
            auto tlc = triangle_largest_cosine<ScenePos, 3>({
                funpack(t(0).position),
                funpack(t(1).position),
                funpack(t(2).position) });
            if (std::isnan(tlc) || (tlc > 0.999))
            {
                bad_triangles.triangles.push_back(t);
            }
        }
    }
    save_obj<CompressedScenePos>(filename, { bad_triangles.triangle_array() });
}

OsmMapResource::~OsmMapResource()
{}

void OsmMapResource::preload(const RenderableResourceFilter& filter) {
    hri_.preload(filter);
    #ifndef WITHOUT_GRAPHICS
    ColoredVertexArrayResource(buildings_).preload(filter);
    #endif
    auto preload_styles = [&](const TerrainStyle& style) {
        if (style.is_visible()) {
            for (const auto& p : style.config.near_resource_names_valley_regular) {
                scene_node_resources_.preload_single(p.name, filter);
            }
            for (const auto& p : style.config.near_resource_names_mountain_regular) {
                scene_node_resources_.preload_single(p.name, filter);
            }
            for (const auto& p : style.config.near_resource_names_valley_dirt) {
                scene_node_resources_.preload_single(p.name, filter);
            }
            for (const auto& p : style.config.near_resource_names_mountain_dirt) {
                scene_node_resources_.preload_single(p.name, filter);
            }
        }
        };
    preload_styles(terrain_styles_.street_mud_terrain_style);
    preload_styles(terrain_styles_.path_mud_terrain_style);
    preload_styles(terrain_styles_.near_grass_terrain_style);
    preload_styles(terrain_styles_.far_grass_terrain_style);
    preload_styles(terrain_styles_.near_wayside1_grass_terrain_style);
    preload_styles(terrain_styles_.near_wayside2_grass_terrain_style);
    preload_styles(terrain_styles_.near_flowers_terrain_style);
    preload_styles(terrain_styles_.far_flowers_terrain_style);
    preload_styles(terrain_styles_.near_trees_terrain_style);
    preload_styles(terrain_styles_.far_trees_terrain_style);
    preload_styles(terrain_styles_.no_grass_decals_terrain_style);
}

TerrainTriangles OsmMapResource::terrain_triangles() const {
    return TerrainTriangles{
        .grass = tl_terrain_->contains(TerrainType::GRASS) ? &(*tl_terrain_)[TerrainType::GRASS]->triangles : nullptr,
        .elevated_grass = tl_terrain_->contains(TerrainType::ELEVATED_GRASS) ? &(*tl_terrain_)[TerrainType::ELEVATED_GRASS]->triangles : nullptr,
        .wayside1_grass = tl_terrain_->contains(TerrainType::WAYSIDE1_GRASS) ? &(*tl_terrain_)[TerrainType::WAYSIDE1_GRASS]->triangles : nullptr,
        .wayside2_grass = tl_terrain_->contains(TerrainType::WAYSIDE2_GRASS) ? &(*tl_terrain_)[TerrainType::WAYSIDE2_GRASS]->triangles : nullptr,
        .flowers = tl_terrain_->contains(TerrainType::FLOWERS) ? &(*tl_terrain_)[TerrainType::FLOWERS]->triangles : nullptr,
        .trees = tl_terrain_->contains(TerrainType::TREES) ? &(*tl_terrain_)[TerrainType::TREES]->triangles : nullptr,
        .street_mud_grass = tl_mud_street_visuals_ != nullptr ? &tl_mud_street_visuals_->triangles : nullptr,
        .path_mud_grass = tl_mud_path_visuals_ != nullptr ? &tl_mud_path_visuals_->triangles : nullptr,
    };
}

std::list<const UUList<FixedArray<ColoredVertex<CompressedScenePos>, 3>>*> OsmMapResource::no_grass() const {
    std::list<const UUList<FixedArray<ColoredVertex<CompressedScenePos>, 3>>*> result;
    for (const auto& lst : tls_no_grass_) {
        result.push_back(&lst->triangles);
    }
    return result;
}

void OsmMapResource::instantiate_root_renderables(const RootInstantiationOptions& options) const
{
    MALLOC_GUARD(malloc_guard, "OsmMapResource::instantiate_root_renderables");
    {
        std::list<VariableAndHash<std::string>> instantiated_nodes;
        hri_.instantiate_root_renderables(RootInstantiationOptions{
            #ifndef WITHOUT_GRAPHICS
            .rendering_resources = options.rendering_resources,
            .imposters = options.imposters,
            #endif
            .supply_depots = options.supply_depots,
            .instantiated_nodes = &instantiated_nodes,
            .instance_name = options.instance_name,
            .absolute_model_matrix = options.absolute_model_matrix,
            .scene = options.scene,
            .max_imposter_texture_size = options.max_imposter_texture_size,
            .renderable_resource_filter = options.renderable_resource_filter});
        if (water_animation_duration_ != std::chrono::steady_clock::duration{0}) {
            // This code is for AggregateMode::NODE_GRID_TRIANGLES
            for (const auto& n : instantiated_nodes) {
                options.scene.get_node(n, CURRENT_SOURCE_LOCATION)->set_animation_state(
                    std::unique_ptr<AnimationState>(new AnimationState{
                        .reference_time{
                            PeriodicReferenceTime{
                                std::chrono::steady_clock::now(),
                                water_animation_duration_}}}),
                    AnimationStateAlreadyExistsBehavior::THROW);
            }
            // // This code is for AggregateMode::ONCE
            // options.scene.set_animation_state(
            //     std::unique_ptr<AnimationState>(new AnimationState{
            //         .periodic_reference_time{
            //             std::chrono::steady_clock::now(),
            //             water_animation_duration_}}),
            //     AnimationStateAlreadyExistsBehavior::THROW);
        }
        if (options.instantiated_nodes != nullptr) {
            options.instantiated_nodes->splice(
                options.instantiated_nodes->end(),
                std::move(instantiated_nodes));
        }
    }
    std::make_shared<ColoredVertexArrayResource>(buildings_)->instantiate_root_renderables(
        RootInstantiationOptions{
            #ifndef WITHOUT_GRAPHICS
            .rendering_resources = options.rendering_resources,
            #endif
            .instance_name = VariableAndHash<std::string>{ "building" },
            .absolute_model_matrix = options.absolute_model_matrix,
            .scene = options.scene,
            .renderable_resource_filter = options.renderable_resource_filter
        });
    if (terrain_styles_.requires_renderer()) {
        auto node = make_unique_scene_node(
            options.absolute_model_matrix.t,
            matrix_2_tait_bryan_angles(options.absolute_model_matrix.R),
            options.absolute_model_matrix.get_scale(),
            std::nullopt,
            PoseInterpolationMode::DISABLED);
        node->add_renderable(VariableAndHash<std::string>{ "osm_map_near" }, std::make_shared<RenderableTriangleSampler>(
            scene_node_resources_,
            terrain_styles_,
            terrain_triangles(),
            no_grass(),
            &street_bvh().bvh,
            scale_,
            UpAxis::Z));
        options.scene.auto_add_root_node(
            VariableAndHash<std::string>{*options.instance_name + "_osm_near_world"},
            std::move(node),
            RenderingDynamics::STATIC);
    }
    // if (rbvh_ == nullptr) {
    //     rbvh_ = std::make_shared<BvhResource>(cvas_);
    // }
    // rbvh_->instantiate_child_renderable(options);
}

std::shared_ptr<AnimatedColoredVertexArrays> OsmMapResource::get_arrays(
    const ColoredVertexArrayFilter& filter) const
{
    return hri_.get_arrays(filter);
}

std::shared_ptr<ISceneNodeResource> OsmMapResource::generate_grind_lines(
    float edge_angle,
    float averaged_normal_angle,
    const ColoredVertexArrayFilter& filter) const
{
    return std::make_shared<ColoredVertexArrayResource>(get_arrays(filter))->generate_grind_lines(
        edge_angle,
        averaged_normal_angle,
        filter);
}

void OsmMapResource::modify_physics_material_tags(
    PhysicsMaterial add,
    PhysicsMaterial remove,
    const ColoredVertexArrayFilter& filter)
{
    hri_.modify_physics_material_tags(add, remove, filter);
}

void OsmMapResource::create_barrier_triangle_hitboxes(
    float depth,
    PhysicsMaterial destination_physics_material,
    const ColoredVertexArrayFilter& filter)
{
    try {
        hri_.create_barrier_triangle_hitboxes(depth, destination_physics_material, filter);
    } catch (const TriangleException<CompressedScenePos>& e) {
        handle_triangle_exception(e, "Could not decompose terrain into convex regions");
    }
}

void OsmMapResource::smoothen_edges(
    SmoothnessTarget target,
    float smoothness,
    size_t niterations,
    float decay)
{
    hri_.smoothen_edges(target, smoothness, niterations, decay);
}

TransformationMatrix<double, double, 3> OsmMapResource::get_geographic_mapping(
    const TransformationMatrix<double, double, 3>& absolute_model_matrix) const
{
    return get_geographic_mapping_3d(normalization_matrix_, absolute_model_matrix, scale_);
}

std::list<SpawnPoint> OsmMapResource::get_spawn_points() const {
    return spawn_points_;
}

WayPointSandboxes OsmMapResource::get_way_points() const {
    return way_points_;
}

void OsmMapResource::print(std::ostream& ostr) const {
    ostr << "OsmMapResource\n";
    for (const auto& cva : hri_.acvas->scvas) {
        cva->print_stats(ostr);
    }
    for (const auto& cva : hri_.acvas->dcvas) {
        cva->print_stats(ostr);
    }
}

static void plot_way_points_and_obstacles(
    const std::string& filename,
    const PointsAndAdjacencyResource& pa,
    const std::list<FixedArray<CompressedScenePos, 2>>& bounding_contour,
    const std::list<FixedArray<CompressedScenePos, 3>>& hitbox_positions)
{
    std::list<FixedArray<CompressedScenePos, 3, 2>> triangles;
    std::list<FixedArray<CompressedScenePos, 2, 2>> edges;
    std::list<std::list<FixedArray<CompressedScenePos, 2>>> contours;
    std::list<FixedArray<CompressedScenePos, 2>> highlighted_nodes;
    for (size_t c = 0; c < pa.adjacency.shape(1); ++c) {
        for (const auto& [r, _] : pa.adjacency.column(c)) {
            if (r != c) {
                edges.emplace_back(
                    FixedArray<CompressedScenePos, 2>{pa.points.at(c).position(0), pa.points.at(c).position(1)},
                    FixedArray<CompressedScenePos, 2>{pa.points.at(r).position(0), pa.points.at(r).position(1)});
            }
        }
    }
    contours.push_back(bounding_contour);
    for (const auto& p : hitbox_positions) {
        highlighted_nodes.emplace_back(p(0), p(1));
    }
    if (!edges.empty() || !highlighted_nodes.empty()) {
        plot_mesh_svg(filename, 600., 600., triangles, edges, contours, highlighted_nodes);
    }
}

void OsmMapResource::print_waypoints_if_requested(const std::string& debug_prefix) const {
    if (auto wf = try_getenv("OSM_WAYPOINT_PREFIX"); wf.has_value()) {
        auto rs = try_getenv("OSM_WAYPOINT_BBOX_RADIUS");
        if (!rs.has_value()) {
            throw std::runtime_error("Please specify the \"OSM_WAYPOINT_BBOX_RADIUS\" environment variable (should be half the scaled map size)");
        }
        CompressedScenePos r = safe_stocs(*rs);
        // way_points_.at(WayPointLocation::STREET).plot(wf + debug_prefix + "street.svg", 600, 600, 0.1f);
        // way_points_.at(WayPointLocation::SIDEWALK).plot(wf + debug_prefix + "sidewalk.svg", 600, 600, 0.1f);
        // way_points_.at(WayPointLocation::EXPLICIT).plot(wf + debug_prefix + "explicit.svg", 600, 600, 0.1f);

        std::list<FixedArray<CompressedScenePos, 2>> bounding_contour{
            FixedArray<CompressedScenePos, 2>{-r, -r},
            FixedArray<CompressedScenePos, 2>{+r, -r},
            FixedArray<CompressedScenePos, 2>{+r, +r},
            FixedArray<CompressedScenePos, 2>{-r, +r},
            FixedArray<CompressedScenePos, 2>{-r, -r}};
        auto hitbox_positions = hri_.bri->hitbox_positions(scene_node_resources_);
        if (auto it = way_points_.try_get(JoinedWayPointSandbox::STREET); it != nullptr) {
            plot_way_points_and_obstacles(*wf + debug_prefix + "street.svg", *it, bounding_contour, hitbox_positions);
        }
        if (auto it = way_points_.try_get(JoinedWayPointSandbox::SIDEWALK); it != nullptr) {
            plot_way_points_and_obstacles(*wf + debug_prefix + "sidewalk.svg", *it, bounding_contour, hitbox_positions);
        }
        if (auto it = way_points_.try_get(JoinedWayPointSandbox::EXPLICIT_GROUND); it != nullptr) {
            plot_way_points_and_obstacles(*wf + debug_prefix + "explicit_ground.svg", *it, bounding_contour, hitbox_positions);
        }
        if (auto it = way_points_.try_get(JoinedWayPointSandbox::RUNWAY_OR_TAXIWAY_OR_AIRWAY); it != nullptr) {
            plot_way_points_and_obstacles(*wf + debug_prefix + "runway_or_taxiway_or_airway.svg", *it, bounding_contour, hitbox_positions);
        }
    }
}

void OsmMapResource::save_to_obj_file_if_requested(const std::string& debug_prefix) const
{
    if (auto wp = try_getenv("OSM_OBJ_PREFIX"); wp.has_value()) {
        save_to_obj_file(*wp + debug_prefix + ".obj", nullptr);
    }
}

void OsmMapResource::save_bad_triangles_to_obj_file_if_requested(const std::string& debug_prefix) const {
    if (auto wp = try_getenv("OSM_BAD_OBJ_PREFIX"); wp.has_value()) {
        save_bad_triangles_to_obj_file(wp.value() + debug_prefix + ".obj");
    }
}

void OsmMapResource::handle_point_exception3(
    const PointException<CompressedScenePos, 3>& e,
    const std::string& message) const
{
    auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
    throw std::runtime_error(e.str(message, &m));
}

void OsmMapResource::handle_point_exception3(
    const PointException<double, 3>& e,
    const std::string& message) const
{
    auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
    throw std::runtime_error(e.str(message, &m));
}

void OsmMapResource::handle_point_exception2(
    const PointException<CompressedScenePos, 2>& e,
    const std::string& message) const
{
    using C = CompressedScenePos;
    handle_point_exception3(PointException<C, 3>{FixedArray<C, 3>{ e.point(0), e.point(1), (C)0. }, e.what()}, message);
}

void OsmMapResource::handle_point_exception2(
    const PointException<ScenePos, 2>& e,
    const std::string& message) const
{
    handle_point_exception3(PointException<double, 3>{FixedArray<double, 3>{ e.point(0), e.point(1), 0. }, e.what()}, message);
}

void OsmMapResource::handle_point_exception(
    const p2t::PointException& e,
    const std::string& message) const
{
    FixedArray<double, 3> pos{e.point.x, e.point.y, 0.};
    auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
    std::stringstream sstr;
    sstr.precision(15);
    sstr << message << " at position " << m.transform(pos) << " | " << pos << ": " << e.what() << std::endl;
    throw std::runtime_error(sstr.str());
}

void OsmMapResource::handle_edge_exception(
    const p2t::EdgeException& e,
    const std::string& message) const
{
    FixedArray<double, 2, 3> edge{
        FixedArray<double, 3>{ e.edge[0].x, e.edge[0].y, 0.},
        FixedArray<double, 3>{ e.edge[1].x, e.edge[1].y, 0.} };
    auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
    std::stringstream sstr;
    sstr.precision(15);
    sstr << message << " at edge " <<
        m.transform(edge[0]) << " | " << edge[0] << " <-> " <<
        m.transform(edge[1]) << " | " << edge[1] <<
        ": " << e.what() << std::endl;
    throw std::runtime_error(sstr.str());
}

void OsmMapResource::handle_edge_exception(
    const EdgeException<CompressedScenePos>& e,
    const std::string& message) const
{
    auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
    throw std::runtime_error(e.str(message, &m));
}

void OsmMapResource::handle_edge_exception(
    const EdgeException<double>& e,
    const std::string& message) const
{
    auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
    throw std::runtime_error(e.str(message, &m));
}

void OsmMapResource::handle_triangle_exception(
    const TriangleException<CompressedScenePos>& e,
    const std::string& message) const
{
    auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
    throw std::runtime_error(e.str(message, &m));
}

void OsmMapResource::handle_triangle_exception(
    const TriangleException<ScenePos>& e,
    const std::string& message) const
{
    auto m = get_geographic_mapping(TransformationMatrix<double, double, 3>::identity());
    throw std::runtime_error(e.str(message, &m));
}
