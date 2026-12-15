#pragma once
#include <concepts>
#include <cstddef>
#include <type_traits>

namespace Mlib {

template <class T>
concept DenseFixedArray = requires {
    typename std::remove_cvref_t<T>::dense_array_tag;
    typename std::remove_cvref_t<T>::dense_fixed_array_tag;
};

template <class T, class TData>
concept DenseFixedArrayOf =
    DenseFixedArray<T> &&
    std::same_as<typename std::remove_cvref_t<T>::value_type, TData>;

template <class T, size_t... expected_shape>
constexpr bool has_static_shape() noexcept {
    using CleanT = std::remove_cvref_t<T>;
    if constexpr (CleanT::ndim() != sizeof...(expected_shape)) {
        return false;
    } else {
        constexpr size_t expected[] = {expected_shape...};
        for (size_t i = 0; i < sizeof...(expected_shape); ++i) {
            if (CleanT::static_shape(i) != expected[i]) {
                return false;
            }
        }
        return true;
    }
}

template <class T, size_t... expected_shape>
concept DenseFixedArrayWithShape =
    DenseFixedArray<T> && has_static_shape<T, expected_shape...>();

}
