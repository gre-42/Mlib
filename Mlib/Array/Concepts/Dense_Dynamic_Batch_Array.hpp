#pragma once
#include <Mlib/Array/Concepts/Dense_Array.hpp>
#include <Mlib/Array/Concepts/Dense_Dynamic_Array.hpp>
#include <cstddef>
#include <type_traits>

namespace Mlib {

template <class T>
concept DenseDynamicBatchArray = requires {
    typename std::remove_cvref_t<T>::dense_array_tag;
    typename std::remove_cvref_t<T>::dense_dynamic_array_tag;
    typename std::remove_cvref_t<T>::value_type::dense_array_tag;
    typename std::remove_cvref_t<T>::value_type::dense_dynamic_array_tag;
};

template <class T, class TData>
concept DenseDynamicBatchArrayOf =
    DenseDynamicBatchArray<T> &&
    std::same_as<typename std::remove_cvref_t<T>::value_type::value_type, TData>;

template <class T>
concept DenseNonBatchArray =
    DenseArray<T> &&
    !DenseDynamicArray<typename T::value_type>;

}
