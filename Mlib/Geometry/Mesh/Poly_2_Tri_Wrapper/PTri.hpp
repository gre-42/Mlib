#pragma once
#include <Mlib/Geometry/Mesh/Poly_2_Tri_Wrapper/Shapes.hpp>
#include <Mlib/Misc/Pragma_Clang.hpp>
#include <cstddef>

namespace Mlib {

class PTri {
public:
    explicit PTri(p2t::Triangle* v)
        : v{v}
    {}
    inline p2t::Point* operator [] (size_t i) const {
        return v->GetPoint((int)i);
    }
private:
    p2t::Triangle* v;
};

inline std::ostream& operator << (std::ostream& ostr, const p2t::Point& p) {
    ostr << p.x << " " << p.y;
    return ostr;
}

}
