#include "Add_Trees_To_Tree_Nodes.hpp"
#include <Mlib/Osm_Loader/Osm_Map_Resource/Ground_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Map_Resource_Helpers.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Steiner_Point_Info.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Street_Bvh_2d.hpp>
#include <Mlib/Scene_Graph/Resources/Batch_Resource_Instantiator.hpp>
#include <Mlib/Scene_Graph/Resources/Parsed_Resource_Name.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Triangle_Sampler/Resource_Name_Cycle.hpp>
#include <Mlib/Stats/Fast_Random_Number_Generators.hpp>

using namespace Mlib;

class NodeModelStencil {
public:
    virtual bool matches(const Node& node) const = 0;
    virtual void draw(
        const Node& node,
        CompressedScenePos height) = 0;
};

class TreeNodeModelStencil: public NodeModelStencil {
public:
    TreeNodeModelStencil(
        BatchResourceInstantiator& bri,
        ResourceNameCycle& rnc)
        : bri_{bri}
        , rnc_{rnc}
    {}
    virtual bool matches(const Node& node) const override {
        return node.tags.contains("natural", "tree");
    }
    virtual void draw(
        const Node& node,
        CompressedScenePos height) override
    {
        if (auto prn = rnc_.try_multiple_times(10); prn != nullptr) {
            bri_.add_parsed_resource_name(
                node.position,
                height,
                *prn,
                yangle_rng_(),
                scale_rng_());
        }
    }
private:
    BatchResourceInstantiator& bri_;
    ResourceNameCycle& rnc_;
    FastNormalRandomNumberGenerator<float> scale_rng_{0, 1.f, 0.2f};
    FastUniformRandomNumberGenerator<float> yangle_rng_{1, 0.f, 2 * float(M_PI)};
};

class NavigationAidNodeModelStencil: public NodeModelStencil {
public:
    NavigationAidNodeModelStencil(
        BatchResourceInstantiator& bri,
        ResourceNameCycle& generic_rnc,
        std::map<std::string, ResourceNameCycle>& colored_rnc)
        : bri_{bri}
        , generic_rnc_{generic_rnc}
        , colored_rnc_{colored_rnc}
    {}
    virtual bool matches(const Node& node) const override {
        return node.tags.contains("aeroway", "navigationaid");
    }
    virtual void draw(
        const Node& node,
        CompressedScenePos height) override
    {
        auto& rnc = [&]() -> ResourceNameCycle& {
            auto color = node.tags.find("light:colour");
            if (color == node.tags.end()) {
                return generic_rnc_;
            }
            auto res = colored_rnc_.find(color->second);
            if (res == colored_rnc_.end()) {
                throw std::runtime_error(std::format("Unknown light color: \"{}\"", color->second));
            }
            return res->second;
        }();
        if (auto prn = rnc.try_multiple_times(10); prn != nullptr) {
            bri_.add_parsed_resource_name(
                node.position,
                height,
                *prn,
                0.f,    // yangle
                1.f);   // scale 
        }
    }
private:
    BatchResourceInstantiator& bri_;
    ResourceNameCycle& generic_rnc_;
    std::map<std::string, ResourceNameCycle>& colored_rnc_;
};

void add_models_to_nodes(
    NodeModelStencil& stencil,
    float min_dist_to_road,
    const StreetBvh2d& street_bvh,
    const GroundBvh& ground_bvh,
    const std::map<std::string, Node>& nodes,
    float scale)
{
    for (const auto& [_, n] : nodes) {
        if (stencil.matches(n)) {
            const auto& p = n.position;
            if (std::isnan(min_dist_to_road) || !street_bvh.has_neighbor(p, (CompressedScenePos)(min_dist_to_road * scale))) {
                CompressedScenePos height;
                if (ground_bvh.max_height(height, p)) {
                    stencil.draw(n, height);
                }
                // steiner_points.push_back({
                //     .position = {p(0), p(1), 0.f},
                //     .type = SteinerPointType::TREE_NODE,
                //     .distance_to_road = NAN});
            }
        }
    }
}

void Mlib::add_trees_to_tree_nodes(
    BatchResourceInstantiator& bri,
    // std::list<SteinerPointInfo>& steiner_points,
    ResourceNameCycle& rnc,
    float min_dist_to_road,
    const StreetBvh2d& street_bvh,
    const GroundBvh& ground_bvh,
    const std::map<std::string, Node>& nodes,
    float scale)
{
    TreeNodeModelStencil stencil{bri, rnc};
    add_models_to_nodes(
        stencil,
        min_dist_to_road,
        street_bvh,
        ground_bvh,
        nodes,
        scale);
}

void Mlib::add_navigation_aids_to_nodes(
    BatchResourceInstantiator& bri,
    // std::list<SteinerPointInfo>& steiner_points,
    ResourceNameCycle& generic_rnc,
    std::map<std::string, ResourceNameCycle>& colored_rnc,
    float min_dist_to_road,
    const StreetBvh2d& street_bvh,
    const GroundBvh& ground_bvh,
    const std::map<std::string, Node>& nodes,
    float scale)
{
    NavigationAidNodeModelStencil stencil{bri, generic_rnc, colored_rnc};
    add_models_to_nodes(
        stencil,
        min_dist_to_road,
        street_bvh,
        ground_bvh,
        nodes,
        scale);
}
