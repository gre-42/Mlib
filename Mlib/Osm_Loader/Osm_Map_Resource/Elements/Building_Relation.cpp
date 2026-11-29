#include "Building_Relation.hpp"
#include <format>
#include <stdexcept>
#include <unordered_map>

using namespace std::string_view_literals;
using namespace Mlib;

BuildingRole Mlib::building_role_from_string(std::string_view s) {
    static const std::unordered_map<std::string_view, BuildingRole> m{
        {"outline"sv, BuildingRole::OUTLINE},
        {"part"sv, BuildingRole::PART}};
    auto it = m.find(s);
    if (it == m.end()) {
        throw std::runtime_error(std::format("Unknown building role: \"{}\"", s));
    }
    return it->second;
}
