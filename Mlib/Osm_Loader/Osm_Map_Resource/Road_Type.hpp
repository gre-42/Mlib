#pragma once
#include <compare>
#include <cstdint>
#include <string>
#include <string_view>

namespace Mlib {

enum class RoadType: uint32_t {
    NONE = 0,
    PATH = 1 << 0,
    STREET = 1 << 1,
    TAXIWAY = 1 << 2,
    TAXILANE = 1 << 3,
    RUNWAY = 1 << 4,
    RUNWAY_DISPLACED_THRESHOLD = 1 << 5,
    AEROWAY_PARKING_POSITION = 1 << 6,
    WALL = 1 << 7,
    ANY_PLANE_ROAD = TAXIWAY | TAXILANE | AEROWAY_PARKING_POSITION | RUNWAY
};

static inline bool any(RoadType a) {
    return a != RoadType::NONE;
}

static inline RoadType operator & (RoadType a, RoadType b) {
    return (RoadType)((int)a & (int)b);
}

std::string road_type_to_string(RoadType st);
RoadType road_type_from_string(std::string_view s);

std::string to_string(RoadType st);
std::ostream& operator << (std::ostream& ostr, RoadType st);

struct RoadProperties {
    RoadType type;
    size_t nlanes;
    std::strong_ordering operator <=> (const RoadProperties&) const = default;
    explicit operator std::string () const;
};

}
