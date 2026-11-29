#include "For_Each_Building.hpp"
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Building_Relation.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Get_Smooth_Building_Levels.hpp>

using namespace Mlib;

void Mlib::for_each_building(
    const std::map<OrderableFixedArray<CompressedScenePos, 2>, FixedArray<CompressedScenePos, 3>>* displacements,
    const BuildingRelation& building_relation,
    const std::map<std::string, Node>& nodes,
    float scale,
    float max_width,
    DrawBuildingPartType tpe,
    BuildingDetailType detail_type,
    const std::function<bool(const Building&)>& filter,
    const std::function<void(const Building& bu, const BuildingLevelOutline& sw, CompressedScenePos gz)>& operation)
{
    CompressedScenePos gz;
    if (displacements != nullptr) {
        gz = std::numeric_limits<CompressedScenePos>::lowest();
        bool filter_matched = false;
        for (const auto& [bu, role] : building_relation.elements) {
            if (!filter(bu)) {
                continue;
            }
            filter_matched = true;
            if (role != BuildingRole::OUTLINE) {
                continue;
            }
            auto sw = smooth_building_level_outline(bu, nodes, scale, max_width, tpe, detail_type);
            if (sw.outline.empty()) {
                throw std::runtime_error("Smoothed outline is empty");
            }
            for (const auto& v : sw.outline) {
                auto it = displacements->find(make_orderable(v.orig.position()));
                if (it == displacements->end()) {
                    if (bu.min_level == 0) {
                        lerr() << "Building " << bu.id << ": could not determine displacement";
                    }
                    continue;
                }
                gz = std::max(gz, it->second(2));
            }
        }
        if (!filter_matched) {
            return;
        }
        if (gz == std::numeric_limits<CompressedScenePos>::lowest()) {
            throw std::runtime_error(std::format("Could not determine displacement for building_relation {}", building_relation.id));
        }
    } else {
        gz = (CompressedScenePos)0.f;
    }
    for (const auto& [bu, role] : building_relation.elements) {
        if (!filter(bu)) {
            continue;
        }
        auto sw = smooth_building_level_outline(bu, nodes, scale, max_width, tpe, detail_type);
        operation(bu, sw, gz);
    }
}
