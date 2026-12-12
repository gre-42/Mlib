#pragma once
#include <Mlib/Array/Fixed_Array.hpp>
#include <Mlib/Map/Map.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <list>

namespace Mlib {

struct GeoNode {
    FixedArray<double, 2> position;
    Map<std::string, std::string> tags;
};

struct Node {
    FixedArray<CompressedScenePos, 2> position;
    Map<std::string, std::string> tags;
};

struct Way {
    std::list<std::string> nd;
    Map<std::string, std::string> tags;
};

struct Member {
    std::string type;
    std::string ref;
    std::string role;
};

struct Relation {
    std::list<Member> members;
    Map<std::string, std::string> tags;
};

}
