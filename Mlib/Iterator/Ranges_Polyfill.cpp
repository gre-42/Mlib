#include <iterator>
#include <ranges>

namespace polyfill {

template <std::indirectly_readable It>
using iter_const_reference_t =
    std::common_reference_t<const std::iter_value_t<It>&&, std::iter_reference_t<It>>;

// std::ranges::constant_range
template <class R>
concept constant_range =
    std::ranges::input_range<R> &&
    std::same_as<std::ranges::range_reference_t<R>,
                 iter_const_reference_t<std::ranges::iterator_t<R>>>;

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
    iter_const_reference_t<std::ranges::iterator_t<R>>;

} // namespace polyfill
