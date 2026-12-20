#pragma once
#include <chrono>
#include <cstddef>

namespace Mlib {

class GeographicMapping;
template <class TData, size_t n>
struct FixedScaledUnitVector;

struct StaticWorld {
    const GeographicMapping* geographic_mapping;
    const FixedScaledUnitVector<float, 3>* gravity;
    const FixedScaledUnitVector<float, 3>* wind;
    std::chrono::steady_clock::time_point time;
};

}
