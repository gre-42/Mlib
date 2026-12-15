#pragma once
#include <Mlib/Array/Concepts/Dense_Array.hpp>

namespace Mlib {

template <DenseArray TArray>
auto floor(const TArray& a) {
    return a.applied([](const auto& v){ return std::floor(v); });
}

}
