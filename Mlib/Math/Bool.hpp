#pragma once
#include <Mlib/Array/Concepts/Dense_Array.hpp>

namespace Mlib {

template <DenseArrayOf<bool> TArrayA, DenseArrayOf<bool> TArrayB>
inline TArrayA& operator |= (TArrayA& a, const TArrayB& b) {
    auto af = a.flat_begin();
    auto bf = b.flat_begin();
    while (af != a.flat_end()) {
        *af++ |= *bf++;
    }
    return a;
}

template <DenseArrayOf<bool> TArrayA, DenseArrayOf<bool> TArrayB>
inline auto operator | (const TArrayA& a, const TArrayB& b) {
    return a.array_array_binop(b, [](bool x, bool y){return x | y;});
}

}
