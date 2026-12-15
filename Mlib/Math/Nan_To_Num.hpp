#pragma once
#include <Mlib/Array/Concepts/Dense_Array.hpp>

namespace Mlib {

template <DenseArray TArray>
auto nan_to_num(const TArray& a, const typename TArray::value_type& num) {
    return a.applied([&num](const auto& v){ return std::isnan(v) ? num : v ; });
}

}
