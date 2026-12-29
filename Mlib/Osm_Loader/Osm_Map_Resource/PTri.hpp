#pragma once
#include <Mlib/Misc/Pragma_Clang.hpp>
#include <cstddef>
PRAGMA_CLANG_DIAGNOSTIC_PUSH
PRAGMA_CLANG_DIAGNOSTIC_IGNORED(-Wignored-attributes)
#include <poly2tri/poly2tri.h>
PRAGMA_CLANG_DIAGNOSTIC_POP

namespace Mlib {

class PTri {
public:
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
