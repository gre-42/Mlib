#pragma once
#include <cstddef>
#include <type_traits>

namespace Mlib {

template <class T>
concept DenseDynamicArray = requires {
    typename std::remove_cvref_t<T>::dense_array_tag;
    typename std::remove_cvref_t<T>::dense_dynamic_array_tag;
};

template <class T, class TData>
concept DenseDynamicArrayOf =
    DenseDynamicArray<T> &&
    std::same_as<typename std::remove_cvref_t<T>::value_type, TData>;

}
