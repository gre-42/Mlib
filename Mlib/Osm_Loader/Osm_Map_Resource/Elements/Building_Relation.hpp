#pragma once
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Building.hpp>
#include <list>
#include <string_view>

namespace Mlib {

enum class BuildingRole {
    OUTLINE,
    PART
};

struct BuildingAndRole {
    Building building;
    BuildingRole role;
};

BuildingRole building_role_from_string(std::string_view s);

struct BuildingRelation {
    std::string id;
    std::list<BuildingAndRole> elements;
};

}
