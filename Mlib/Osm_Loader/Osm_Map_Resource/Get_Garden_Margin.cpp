#include "Get_Garden_Margin.hpp"
#include <Mlib/Math/Blend.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Draw_Building_Part_Type.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Building_Relation.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Smooth_Building_Levels.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Map_Resource_Helpers.hpp>
#include <Mlib/Strings/String_View_To_Scene_Pos.hpp>

using namespace Mlib;

std::map<OrderableFixedArray<CompressedScenePos, 2>, CompressedScenePos> Mlib::get_garden_margin(
    const std::list<BuildingRelation>& building_relations,
    const std::map<std::string, Node>& nodes,
    double scale,
    double max_length)
{
    std::map<OrderableFixedArray<CompressedScenePos, 2>, CompressedScenePos> result;
    for (const auto& br : building_relations) {
        for (const auto& bt : br.elements) {
            if (bt.building.min_level != 0) {
                continue;
            }
            auto outline = smooth_building_level_outline(
                bt.building,
                nodes,
                scale,
                max_length,
                DrawBuildingPartType::GROUND,
                BuildingDetailType::COMBINED);
            
            for (const auto& v : outline.outline) {
                if (v.orig.a0 == 1) {
                    auto it = v.orig.n0.tags.find("garden_margin");
                    if (it != v.orig.n0.tags.end()) {
                        result[make_orderable(v.orig.n0.position)] = safe_sto<CompressedScenePos>(it->second);
                    }
                } else {
                    auto it0 = v.orig.n0.tags.find("garden_margin");
                    auto it1 = v.orig.n1.tags.find("garden_margin");
                    if ((it0 != v.orig.n0.tags.end()) &&
                        (it1 != v.orig.n1.tags.end()))
                    {
                        auto p0 = safe_sto<CompressedScenePos>(it0->second);
                        auto p1 = safe_sto<CompressedScenePos>(it1->second);
                        result[make_orderable(v.orig.position())] = blend(p0, p1, v.orig.a0, v.orig.a1);
                    }
                }
            }
        }
    }
    return result;
}
