#include "Parse_Osm_Xml.hpp"
#include <Mlib/Compression/Compressed_File.hpp>
#include <Mlib/Geography/Geographic_Coordinates.hpp>
#include <Mlib/Math/Fixed_Math.hpp>
#include <Mlib/Math/Orderable_Fixed_Array.hpp>
#include <Mlib/Os/Os.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Map_Resource_Helpers.hpp>
#include <Mlib/Regex/Regex_Select.hpp>
#include <Mlib/Stats/Min_Max.hpp>
#include <Mlib/Strings/String_View_To_Number.hpp>
#include <Mlib/Testing/Assert.hpp>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

using namespace Mlib;

OsmBounds::OsmBounds(double scale)
    : scale_{ scale }
    , bounds_merged_{ AxisAlignedBoundingBox<double, 2>::empty() }
    , result_obtained_{ false }
    , normalized_points_{ ScaleMode::NONE, OffsetMode::CENTERED }
{}

void OsmBounds::extend(const AxisAlignedBoundingBox<double, 2>& aabb)
{
    if (result_obtained_) {
        throw std::runtime_error("OSM bounds extended after results were obtained");
    }
    bounds_merged_.extend(aabb);
    if (normalization_matrix_.has_value()) {
        linfo() << "merged bounds";
        linfo() << "min lat " << std::setprecision(18) << bounds_merged_.min(0);
        linfo() << "min lon " << std::setprecision(18) << bounds_merged_.min(1);
        linfo() << "max lat " << std::setprecision(18) << bounds_merged_.max(0);
        linfo() << "max lon " << std::setprecision(18) << bounds_merged_.max(1);
    }
    auto coords_ref = bounds_merged_.center();
    auto m = latitude_longitude_2_meters_mapping(
        coords_ref(0),
        coords_ref(1)).pre_scaled(scale_);
    FixedArray<double, 2> min = m.transform(bounds_merged_.min);
    FixedArray<double, 2> max = m.transform(bounds_merged_.max);
    // Scale converts from meters to e.g. kilometers
    normalized_points_.set_min(min);
    normalized_points_.set_max(max);
    normalization_matrix_ = normalized_points_.normalization_matrix() * m;
}

const NormalizedPointsFixed<double>& OsmBounds::normalized_points() const {
    if (!normalization_matrix_.has_value()) {
        throw std::runtime_error("Normalization-matrix undefined. Bounds-section missing?");
    }
    result_obtained_ = true;
    return normalized_points_;
}

const TransformationMatrix<double, double, 2>& OsmBounds::normalization_matrix() const {
    if (!normalization_matrix_.has_value()) {
        throw std::runtime_error("Normalization-matrix undefined. Bounds-section missing?");
    }
    result_obtained_ = true;
    return *normalization_matrix_;
}

void Mlib::parse_osm_xml(
    const std::string& filename,
    OsmBounds& bounds,
    std::map<std::string, Node>& nodes,
    std::map<std::string, Way>& ways,
    std::map<std::string, Relation>& relations,
    NodeOutOfBoundsBehavior node_out_of_bounds_behavior,
    LayerRole layer_role,
    const TransformationMatrix<double, double, 2>& layer_transform,
    const std::string& layer_prefix)
{
    auto compressed_file = CompressedFile{filename};
    auto ifs = compressed_file.decompressed_ifstream();
    if (ifs->fail()) {
        throw std::runtime_error("Could not open OSM XML-file for read: \"" + filename + '"');
    }
    static const DECLARE_REGEX(node_reg, "^ +<node id=[\"'](-?\\w+)[\"'](?: action=[\"']([^\"']+)[\"'])? .*visible=[\"'](true|false)[\"'].* lat=[\"']([\\w.-]+)[\"'] lon=[\"']([\\w.-]+)[\"'].*>$");
    static const DECLARE_REGEX(node_end_reg, " +</node>");
    static const DECLARE_REGEX(way_reg, "^ +<way id=[\"'](-?\\w+)[\"'](?: action=[\"']([^\"']+)[\"'])? .*visible=[\"'](true|false)[\"'].*>$");
    static const DECLARE_REGEX(way_end_reg, "^ +</way>$");
    static const DECLARE_REGEX(node_ref_reg, "^  +<nd ref=[\"'](-?\\w+)[\"'] */>$");
    static const DECLARE_REGEX(relation_reg, "^ +<relation id=[\"'](-?\\w+)[\"'](?: action=[\"']([^\"']+)[\"'])? .*visible=[\"'](true|false)[\"'].*>$");
    static const DECLARE_REGEX(relation_end_reg, "^ +</relation>$");
    static const DECLARE_REGEX(member_reg, "^  +<member type=[\"'](-?\\w+)[\"'] ref=[\"'](-?\\w+)[\"'] role=[\"'](-?[^\"']*)[\"'] */>$");
    static const DECLARE_REGEX(bounds_reg, " +<bounds minlat=[\"']([\\w.-]+)[\"'] minlon=[\"']([\\w.-]+)[\"'] maxlat=[\"']([\\w.-]+)[\"'] maxlon=[\"']([\\w.-]+)[\"'](?: origin=[\"'].*[\"'])? */>$");
    static const DECLARE_REGEX(tag_reg, "  +<tag k=[\"']([\\w:;.&|*=-]+)[\"'] v=[\"'](.*)[\"'] */>$");
    static const DECLARE_REGEX(ignored_reg,
        "^(?:"
        "<\\?xml .*|"
        "<osm .*|"
        " +<node.*action=[\"']delete[\"'].*/>|"
        "</osm>)$");

    FixedArray<double, 2> current_node_position = fixed_nans<double, 2>();
    std::string current_node = "<none>";
    std::string current_way = "<none>";
    std::string current_relation = "<none>";
    std::map<OrderableFixedArray<CompressedScenePos, 2>, std::string> ordered_node_positions;
    uint32_t nduplicates_remaining = 20;

    std::string line;
    while(std::getline(*ifs, line)) {
        if (line.length() > 0 && line[line.length() - 1] == '\r') {
            line = line.substr(0, line.length() - 1);
        }
        if (line.length() == 0) {
            continue;
        }
        Mlib::re::cmatch match;
        if (Mlib::re::regex_match(line, ignored_reg)) {
            // do nothing
        } else if (Mlib::re::regex_match(line, match, bounds_reg)) {
            [&](){
                switch (layer_role) {
                case LayerRole::GLOBAL:
                {
                    if (!nodes.empty()) {
                        throw std::runtime_error("Found bounds section, but nodes were already computed");
                    }
                    FixedArray<double, 2> bounds_min{
                        safe_stod(match[1].str()),
                        safe_stod(match[2].str())};
                    FixedArray<double, 2> bounds_max{
                        safe_stod(match[3].str()),
                        safe_stod(match[4].str())};
                    bounds.extend(AxisAlignedBoundingBox<double, 2>::from_min_max(bounds_min, bounds_max));
                    return;
                }
                case LayerRole::REGION:
                    // Do nothing
                    return;
                };
                throw std::runtime_error("Unknown layer role");
            }();
        } else if (Mlib::re::regex_match(line, match, node_reg)) {
            current_way = "<none>";
            current_relation = "<none>";
            std::string action = match[2].str();
            std::string visible = match[3].str();
            if ((action != "delete") && (visible == "true")) {
                current_node = layer_prefix + match[1].str();
                std::string lat = match[4].str();
                std::string lon = match[5].str();
                if (nodes.find(current_node) != nodes.end()) {
                    throw std::runtime_error("Found duplicate node id: " + current_node);
                }
                current_node_position = FixedArray<double, 2>{
                    safe_stod(lat),
                    safe_stod(lon)};
                auto pos = layer_transform.transform(bounds.normalization_matrix().transform(current_node_position)).casted<CompressedScenePos>();
                auto opos = OrderableFixedArray<CompressedScenePos, 2>{ pos };
                if (auto it = ordered_node_positions.find(opos); it != ordered_node_positions.end()) {
                    if (nduplicates_remaining > 0) {
                        lwarn() << "Detected duplicate points: " + current_node + ", " + it->second;
                        if (nduplicates_remaining == 1) {
                            lwarn() << "Further warnings suppressed";
                        }
                        --nduplicates_remaining;
                    }
                } else {
                    ordered_node_positions.insert(std::make_pair(opos, current_node));
                }
                nodes.insert(std::make_pair(current_node, Node{.position = pos}));
                // float dist = sum(squared(pos - FixedArray<float, 2>{-0.801262, 0.0782831}));
                // if (dist < 1e-3) {
                //     lerr() << "err: " << dist << " " << match[1].str();
                // }
            } else {
                current_node = "<none>";
            }
        } else if (Mlib::re::regex_match(line, match, node_end_reg)) {
            if ((current_node != "<none>") && !nodes.at(current_node).tags.contains("height_reference", "water")) {
                if (any(isnan(current_node_position))) {
                    throw std::runtime_error("Closing node tag with NAN position");
                }
                if (node_out_of_bounds_behavior == NodeOutOfBoundsBehavior::THROW) {
                    if (any(current_node_position < bounds.aabb().min - FixedArray<double, 2>{0.01, 0.01})) {
                        std::stringstream sstr;
                        sstr << "Node with ID " << current_node << " and coordinates " << current_node_position << " is out of minimum bounds " << bounds.aabb().min;
                        throw std::runtime_error(sstr.str());
                    }
                    if (any(current_node_position > bounds.aabb().max + FixedArray<double, 2>{0.01, 0.01})) {
                        std::stringstream sstr;
                        sstr << "Node with ID " << current_node << " and coordinates " << current_node_position << " is out of maximum bounds " << bounds.aabb().max;
                        throw std::runtime_error(sstr.str());
                    }
                }
            }
            current_node_position = fixed_nans<double, 2>();
        } else if (Mlib::re::regex_match(line, match, way_reg)) {
            current_node = "<none>";
            current_relation = "<none>";
            std::string action = match[2].str();
            std::string visible = match[3].str();
            if ((action != "delete") && (visible == "true")) {
                std::string way_id = match[1].str();
                current_way = layer_prefix + way_id;
                ways.insert(std::make_pair(current_way, Way()));
            } else {
                current_way = "<invisible>";
            }
        } else if (Mlib::re::regex_match(line, match, node_ref_reg)) {
            if (current_way == "<none>") {
                throw std::runtime_error("No current way");
            }
            if (current_way != "<invisible>") {
                auto it = ways.find(current_way);
                if (it == ways.end()) {
                    throw std::runtime_error("Could not find way with ID " + current_way);
                }
                it->second.nd.push_back(layer_prefix + match[1].str());
            }
        } else if (Mlib::re::regex_match(line, match, relation_reg)) {
            current_node = "<none>";
            current_way = "<none>";
            std::string action = match[2].str();
            std::string visible = match[3].str();
            if ((action != "delete") && (visible == "true")) {
                std::string relation_id = layer_prefix + match[1].str();
                current_relation = relation_id;
                relations.insert(std::make_pair(current_relation, Relation()));
            } else {
                current_relation = "<invisible>";
            }
        } else if (Mlib::re::regex_match(line, match, member_reg)) {
            if (current_relation == "<none>") {
                throw std::runtime_error("No current relation");
            }
            if (current_relation != "<invisible>") {
                auto it = relations.find(current_relation);
                if (it == relations.end()) {
                    throw std::runtime_error("Could not find relation with ID " + current_relation);
                }
                it->second.members.emplace_back(match[1].str(), match[2].str(), match[3].str());
            }
        } else if (Mlib::re::regex_match(line, match, tag_reg)) {
            if (int(current_node != "<none>") + int(current_way != "<none>") + int(current_relation != "<none>") > 1) {
                throw std::runtime_error(std::format("Node: {}, way: {}, relation: {}", current_node, current_way, current_relation));
            }
            auto tag = std::make_pair(match[1].str(), match[2].str());
            if (current_node != "<none>") {
                auto it = nodes.find(current_node);
                if (it == nodes.end()) {
                    throw std::runtime_error("Could not find node with ID " + current_node);
                }
                if (!it->second.tags.insert(tag).second) {
                    throw std::runtime_error("Duplicate node tag " + tag.first + " for node with ID " + current_node);
                }
            }
            if (current_way != "<none>") {
                if (current_way != "<invisible>") {
                    auto it = ways.find(current_way);
                    if (it == ways.end()) {
                        throw std::runtime_error("Could not find way with ID " + current_way);
                    }
                    if (!it->second.tags.insert(tag).second) {
                        throw std::runtime_error("Duplicate way tag " + tag.first);
                    }
                }
            }
            if (current_relation != "<none>") {
                if (current_relation != "<invisible>") {
                    auto it = relations.find(current_relation);
                    if (it == relations.end()) {
                        throw std::runtime_error("Could not find relation with ID " + current_relation);
                    }
                    if (!it->second.tags.insert(tag).second) {
                        throw std::runtime_error("Duplicate relation tag " + tag.first);
                    }
                }
            }
        } else if (Mlib::re::regex_match(line, way_end_reg)) {
            current_way = "<none>";
        } else if (Mlib::re::regex_match(line, relation_end_reg)) {
            current_way = "<none>";
        } else {
            throw std::runtime_error("Could not parse line " + line);
        }
    }

    if (!ifs->eof() && ifs->fail()) {
        throw std::runtime_error("Parse OSM XML: Error reading from file \"" + filename + '"');
    }
}
