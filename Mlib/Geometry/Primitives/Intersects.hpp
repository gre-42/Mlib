#pragma once
#include <Mlib/Array/Fixed_Array.hpp>
#include <concepts>
#include <type_traits>
#include <utility>

namespace Mlib {

template <class A, class B>
struct Intersects {};

template <class A, class B>
concept HasApplyIntersects = requires(A&& a, B&& b) {
    { Intersects<std::remove_cvref_t<A>, std::remove_cvref_t<B>>::apply(
        std::forward<A>(a), std::forward<B>(b)
    ) } -> std::convertible_to<bool>;
};

template <class A, class B>
concept HasIntersects = requires(A&& a, B&& b) {
    { std::forward<A>(a).intersects(std::forward<B>(b)) } -> std::convertible_to<bool>;
};

namespace detail {
    struct ApplyIntersectsCPO {
        template <class A, class B>
            requires HasApplyIntersects<A, B> || HasApplyIntersects<B, A> || 
                     HasIntersects<A, B>      || HasIntersects<B, A>
        constexpr bool operator()(A&& a, B&& b) const {
            if constexpr (HasApplyIntersects<A, B>) {
                return Intersects<std::remove_cvref_t<A>, std::remove_cvref_t<B>>::apply(
                    std::forward<A>(a), std::forward<B>(b)
                );
            } else if constexpr (HasApplyIntersects<B, A>) {
                return Intersects<std::remove_cvref_t<B>, std::remove_cvref_t<A>>::apply(
                    std::forward<B>(b), std::forward<A>(a)
                );
            } else if constexpr (HasIntersects<A, B>) {
                return std::forward<A>(a).intersects(std::forward<B>(b));
            } else {
                return std::forward<B>(b).intersects(std::forward<A>(a));
            }
        }
    };
}

inline constexpr detail::ApplyIntersectsCPO intersects{};

template <class Volume, class Point>
concept HasContains = requires(const Volume& v, const Point& p) {
    { v.contains(p) } -> std::convertible_to<bool>;
};

template <class TData, std::size_t tndim, class Volume>
    requires HasContains<Volume, FixedArray<TData, tndim>>
struct Intersects<Volume, FixedArray<TData, tndim>> {
    static constexpr bool apply(const Volume& a, const FixedArray<TData, tndim>& b) {
        return a.contains(b);
    }
};

}
