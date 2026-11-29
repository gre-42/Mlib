#pragma once
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <map>
#include <string>

namespace Mlib {

struct Node;
struct Building;
struct BuildingRelation;
struct BuildingLevelOutline;
enum class DrawBuildingPartType;
enum class BuildingDetailType;
template <class TData, size_t... tshape>
class OrderableFixedArray;
template <typename TData, size_t... tshape>
class FixedArray;

void for_each_building(
    const std::map<OrderableFixedArray<CompressedScenePos, 2>, FixedArray<CompressedScenePos, 3>>* displacements,
    const BuildingRelation& building_relation,
    const std::map<std::string, Node>& nodes,
    float scale,
    float max_width,
    DrawBuildingPartType tpe,
    BuildingDetailType detail_type,
    const std::function<bool(const Building&)>& filter,
    const std::function<void(const Building&, const BuildingLevelOutline& sw, CompressedScenePos gz)>& operation);

}
