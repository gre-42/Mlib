#include "Save_Osm_Xml.hpp"
#include <Mlib/Os/Os.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Elements.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Bounds.hpp>

using namespace Mlib;

void Mlib::save_osm_xml(
    const Utf8Path& filename,
    FileStorageLocationTypes location_types,
    const OsmBounds& bounds,
    const std::map<std::string, Node>& nodes,
    const std::map<std::string, Way>& ways,
    const std::optional<std::set<std::string>>& preserved_tags)
{
    auto f = create_ofstream(filename, std::ios::binary, location_types);
    if (f->fail()) {
        throw std::runtime_error(std::format("Could not open file for write: \"{}\"", filename.string()));
    }
    const auto& aabb = bounds.lat_lon_aabb();
    const auto& nm = bounds.normalization_matrix();
    *f << "<?xml version='1.0' encoding='UTF-8'?>\n";
    *f << "<osm version='0.6' generator='Mlib'>\n";
    *f << std::format(
        "  <bounds minlat='{}' minlon='{}' maxlat='{}' maxlon='{}' origin='CGImap 0.8.3 (444443 thorn-02.openstreetmap.org)' />\n",
        aabb.min(0), aabb.min(1), aabb.max(0), aabb.max(1));
    std::map<std::string, int64_t> node_id_map;
    auto add_node_id = [&node_id_map](std::string s){
        auto i = -1 - integral_cast<int64_t>(node_id_map.size());
        if (!node_id_map.try_emplace(std::move(s), i).second) {
            throw std::runtime_error(std::format("Could not add node ID {}", s));
        }
        return i;
    };
    std::map<std::string, int64_t> way_id_map;
    auto add_way_id = [&way_id_map](std::string s){
        auto i = -1 - integral_cast<int64_t>(way_id_map.size());
        if (!way_id_map.try_emplace(std::move(s), i).second) {
            throw std::runtime_error(std::format("Could not add way ID {}", s));
        }
        return i;
    };
    for (const auto& [id, node] : nodes) {
        auto i = add_node_id(id);
        auto lat_no = nm.itransform(funpack(node.position));
        *f << std::format("  <node id='{}' action='modify' visible='true' lat='{}' lon='{}' />\n", i, lat_no(0), lat_no(1));
    }
    for (const auto& [id, way] : ways) {
        auto i = add_way_id(id);
        *f << std::format("  <way id='{}' action='modify' visible='true'>\n", i);
        for (const auto& nd : way.nd) {
            auto j = node_id_map.find(nd);
            if (j == node_id_map.end()) {
                throw std::runtime_error(std::format("Could not find node with ID \"{}\"", nd));
            }
            *f << std::format("    <nd ref='{}' />\n", j->second);
        }
        for (const auto& [key, value] : way.tags) {
            if (preserved_tags.has_value() && !preserved_tags->contains(key)) {
                continue;
            }
            *f << std::format("    <tag k='{}' v='{}' />\n", key, value);
        }
        *f << "  </way>\n";
    }
    *f << "</osm>\n";
    f->flush();
    if (f->fail()) {
        throw std::runtime_error(std::format("Could not write to file \"{}\"", filename.string()));
    }
}
