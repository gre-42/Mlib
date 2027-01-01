#include "Assemble_Osm_Xmls.hpp"
#include <Mlib/Iterator/Enumerate.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Bounds_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Nodes_And_Ways.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Io/Load_Osm_Xml.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Io/Save_Osm_Xml.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Bounds.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Insert.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Resource_Config.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Remove_Elements.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Set_Smoothen_Ways.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Transform_Osm_Nodes.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Truncate_Out_Of_Bounds.hpp>

using namespace Mlib;

void Mlib::assemble_osm_xmls(
    const OsmResourceConfig& config,
    BoundsBvh& bounds_bvh,
    OsmBounds& osm_bounds,
    NodesAndWays& naws)
{
    {
        auto oobb = config.truncate_out_of_bounds
            ? NodeOutOfBoundsBehavior::IGNORE
            : NodeOutOfBoundsBehavior::THROW;
        for (const auto& [i, layer] : enumerate(config.filenames)) {
            NodesAndWays layer_naws;
            OsmBounds layer_bounds{ config.scale };
            load_osm_xml(
                layer,
                layer_bounds,
                layer_naws.geo_nodes,
                layer_naws.ways,
                layer_naws.relations,
                oobb,
                LayerRole::GLOBAL,
                std::format("l{}_", i));
            auto old_aabb = osm_bounds.lat_lon_aabb();
            osm_bounds.extend(layer_bounds.lat_lon_aabb());
            if (!layer_naws.geo_nodes.empty()) {
                if (!naws.nodes.empty() && !(old_aabb == osm_bounds.lat_lon_aabb())) {
                    throw std::runtime_error("OSM bounds extended, but nodes were already added");
                }
                if (config.truncate_out_of_bounds && !layer_bounds.empty()) {
                    truncate_geo_out_of_bounds(layer_naws, layer_bounds.lat_lon_aabb());
                }
            }
            if (!config.with_bridges) {
                remove_bridges(layer_naws);
            }
            if (!config.with_tunnels) {
                remove_tunnels(layer_naws);
            }
            if (!layer_bounds.empty() && !layer_naws.geo_nodes.empty()) {
                bounds_bvh.insert(
                    TransformationMatrix<double, double, 2>::identity(),
                    layer_bounds.global_meters_aabb(osm_bounds.normalization_matrix()),
                    OsmStyle{std::nullopt, config.default_terrain_type});
            }
            transform_osm_nodes(layer_naws, TransformationMatrix<double, double, 2>::identity(), osm_bounds.normalization_matrix());
            naws.merge(layer_naws);
        }
        for (const auto& [i, insert] : enumerate(config.insert)) {
            NodesAndWays inserted_naws;
            OsmBounds inserted_bounds{ config.scale };
            load_osm_xml(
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
            if (!config.with_bridges) {
                remove_bridges(inserted_naws);
            }
            if (!config.with_tunnels) {
                remove_tunnels(inserted_naws);
            }
            remove_map_outer_contour(inserted_naws);
            transform_osm_nodes(inserted_naws, insert.transform, inserted_bounds.normalization_matrix());
            if (config.truncate_out_of_bounds) {
                truncate_meters_out_of_bounds(inserted_naws, bounds_bvh);
            }
            bounds_bvh.insert(insert.transform, inserted_bounds.local_meters_aabb(), insert.style);
            if (insert.style.smoothen_ways.has_value()) {
                set_smoothen_ways(inserted_naws, *insert.style.smoothen_ways);
            }
            naws.merge(inserted_naws);
        }
    }
    if (config.truncate_out_of_bounds) {
        if (osm_bounds.empty()) {
            throw std::runtime_error("OSM bounds not set");
        }
        truncate_meters_out_of_bounds(naws, osm_bounds.local_meters_aabb().casted<CompressedScenePos>());
    }
    if (auto oa = try_getenv("OSM_ASSEMBLED"); oa.has_value()) {
        create_directories(".", FileStorageLocationTypes::TMP_DATA);
        save_osm_xml(
            *oa, FileStorageLocationTypes::TMP_DATA, osm_bounds,
            naws.nodes, naws.ways, std::set<std::string>{"building", "highway"});
    }
}
