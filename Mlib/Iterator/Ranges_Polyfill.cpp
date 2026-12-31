#include <iterator>
#include <ranges>

namespace polyfill {

// std::ranges::constant_range
template <class R>
concept constant_range =
    std::ranges::input_range<R> &&
    std::same_as<std::ranges::range_reference_t<R>,
                 std::iter_const_reference_t<std::ranges::iterator_t<R>>>;

// std::ranges::cbegin
namespace detail {
    template <class T>
    constexpr auto& as_const_range(T& t) noexcept {
        if constexpr (constant_range<T>) {
            return t;
        } else {
            return const_cast<const T&>(t);
        }
    }
} // namespace detail

// std::ranges::range_const_reference_t
template <std::ranges::range R>
using range_const_reference_t =
    std::iter_const_reference_t<std::ranges::iterator_t<R>>;

} // namespace polyfill
