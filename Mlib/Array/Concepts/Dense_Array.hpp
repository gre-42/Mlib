#pragma once
#include <complex>
#include <concepts>
#include <type_traits>

namespace Mlib {

enum class ApplyOverAxisType {
    REDUCE,
    NOREDUCE
};

template <class T>
concept DenseArray = requires() {
    typename std::remove_cvref_t<T>::dense_array_tag;
};

template <class T, class TData>
concept DenseArrayOf =
    DenseArray<T> &&
    std::same_as<typename std::remove_cvref_t<T>::value_type, TData>;

template <class T> inline constexpr bool is_std_complex_v = false;
template <class T> inline constexpr bool is_std_complex_v<std::complex<T>> = true;

template <class T> concept IsComplex  = is_std_complex_v<std::remove_cvref_t<T>>;
template <class T> concept IsScalar   = std::floating_point<T> || std::integral<T> || IsComplex<T>;

template <class TArray, template <class> class Pred>
concept DenseArrayWhere =
    DenseArray<TArray> &&
    Pred<typename std::remove_cvref_t<TArray>::value_type>::value;

template <class T> concept FloatDenseArray    = DenseArray<T> && std::floating_point<typename std::remove_cvref_t<T>::value_type>;
template <class T> concept IntegralDenseArray = DenseArray<T> && std::integral<typename std::remove_cvref_t<T>::value_type>;
template <class T> concept ComplexDenseArray  = DenseArray<T> && IsComplex<typename std::remove_cvref_t<T>::value_type>;
template <class T> concept NumericDenseArray  = DenseArray<T> && IsScalar<typename std::remove_cvref_t<T>::value_type>;

}
