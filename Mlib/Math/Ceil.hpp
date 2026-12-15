#pragma once
#include <Mlib/Array/Concepts/Dense_Array.hpp>

namespace Mlib {

template <DenseArray TArray>
auto ceil(const TArray& a) {
    return a->applied([](const auto& v){ return std::ceil(v); });
}

}
