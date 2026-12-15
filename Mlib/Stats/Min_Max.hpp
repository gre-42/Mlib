#pragma once
#include <Mlib/Math/Math.hpp>
#include <stdexcept>

namespace Mlib {

template <DenseArray TArrayA, DenseArrayOf<typename TArrayA::value_type> TArrayB>
auto maximum(const TArrayA& a, const TArrayB& b) {
    return a.array_array_binop(b, [](const auto& x, const auto& y) { return std::max(x, y); });
}

template <DenseArray TArrayA>
auto maximum(const TArrayA& a, const typename TArrayA::value_type& b) {
    return a.applied([&b](const auto& x) { return std::max(x, b); });
}

template <DenseArray TArrayB>
auto maximum(const typename TArrayB::value_type& a, const TArrayB& b) {
    return b.applied([&a](const auto& x) { return std::max(a, x); });
}

template <DenseArray TArrayA, DenseArrayOf<typename TArrayA::value_type> TArrayB>
auto minimum(const TArrayA& a, const TArrayB& b) {
    return a.array_array_binop(b, [](const auto& x, const auto& y) { return std::min(x, y); });
}

template <DenseArray TArrayA>
auto minimum(const TArrayA& a, const typename TArrayA::value_type& b) {
    return a.applied([&b](const auto& x) { return std::min(x, b); });
}

template <DenseArray TArrayB>
auto minimum(const typename TArrayB::value_type& a, const TArrayB& b) {
    return b.applied([&a](const auto& x) { return std::min(a, x); });
}

template <class TData>
Array<TData> max(const Array<TData>& x, size_t axis) {
    return x.apply_over_axis(axis, ApplyOverAxisType::REDUCE,
        [&](size_t i, size_t k, const Array<TData>& xf, Array<TData>& rf)
        {
            rf(i, k) = -INFINITY;
            for (size_t h = 0; h < x.shape(axis); ++h) {
                rf(i, k) = std::max(rf(i, k), xf(i, h, k));
            }
        });
}

template <class TData>
Array<TData> min(const Array<TData>& x, size_t axis) {
    return x.apply_over_axis(axis, ApplyOverAxisType::REDUCE,
        [&](size_t i, size_t k, const Array<TData>& xf, Array<TData>& rf)
        {
            rf(i, k) = INFINITY;
            for (size_t h = 0; h < x.shape(axis); ++h) {
                rf(i, k) = std::min(rf(i, k), xf(i, h, k));
            }
        });
}

template <DenseArray TArray>
auto max(const TArray& a) {
    auto f = a.flat_iterable();
    if (f.begin() == f.end()) {
        throw std::runtime_error("Cannot determine maximum of array of length 0");
    }
    auto result = *f.begin();
    for (auto it = f.begin() + 1; it != f.end(); ++it) {
        result = std::max(result, *it);
    }
    return result;
}

template <DenseArray TArray>
auto min(const TArray& a) {
    auto f = a.flat_iterable();
    if (f.begin() == f.end()) {
        throw std::runtime_error("Cannot determine minimum of array of length 0");
    }
    auto result = *f.begin();
    for (auto it = f.begin() + 1; it != f.end(); ++it) {
        result = std::min(result, *it);
    }
    return result;
}

template <class TData>
TData nanmax(const Array<TData>& a) {
    return max(a[!Mlib::isnan(a)]);
}

template <class TData>
TData nanmin(const Array<TData>& a) {
    return min(a[!Mlib::isnan(a)]);
}

}
