#pragma once
#include <Mlib/Iterator/Generator.hpp>
#include <concepts>
#include <functional>
#include <ranges>
#include <type_traits>
#include <utility>

namespace Mlib {

template <class T>
concept IterableWithSize = std::ranges::sized_range<T>;

template <class T, class tsize = std::size_t>
class RewindableGeneratorWithSize;

namespace detail {

template <class T>
inline constexpr bool is_rewindable_generator_v = false;

template <class T, class tsize>
inline constexpr bool is_rewindable_generator_v<RewindableGeneratorWithSize<T, tsize>> = true;

template <class T>
inline constexpr bool is_mutable_ref_v =
    std::is_reference_v<T> && !std::is_const_v<std::remove_reference_t<T>>;

template <class Iws, class T>
concept YieldableAs =
    std::convertible_to<std::ranges::range_reference_t<Iws>, T> ||
    (std::is_rvalue_reference_v<T> &&
     is_mutable_ref_v<std::ranges::range_reference_t<Iws>> &&
     std::same_as<
         std::remove_reference_t<std::ranges::range_reference_t<Iws>>,
         std::remove_reference_t<T>>);

} // namespace detail

template <class T, class tsize>
class RewindableGeneratorWithSize {
    using FuncType = std::conditional_t<
        detail::is_mutable_ref_v<T>,
        std::move_only_function<Generator<T>()>,
        std::move_only_function<Generator<T>() const>
    >;

public:
    RewindableGeneratorWithSize(FuncType gen, tsize size)
        : gen_{ std::move(gen) }
        , size_{ size }
    {}

    // Prevent nesting & collisions with copy/move constructors
    template <IterableWithSize Iws>
        requires (!detail::is_rewindable_generator_v<std::remove_cvref_t<Iws>>) &&
                 detail::YieldableAs<Iws, T>
    RewindableGeneratorWithSize(Iws&& iws)
        : gen_{ make_gen(std::forward<Iws>(iws)) }
        , size_{ static_cast<tsize>(std::ranges::size(iws)) }
    {}

    // Explicit move-only semantic
    RewindableGeneratorWithSize(RewindableGeneratorWithSize&&) noexcept = default;
    RewindableGeneratorWithSize& operator=(RewindableGeneratorWithSize&&) noexcept = default;
    RewindableGeneratorWithSize(const RewindableGeneratorWithSize&) = delete;
    RewindableGeneratorWithSize& operator=(const RewindableGeneratorWithSize&) = delete;

    Generator<T> iterable() requires detail::is_mutable_ref_v<T> {
        return gen_();
    }

    Generator<T> iterable() const requires (!detail::is_mutable_ref_v<T>) {
        return gen_();
    }

    tsize size() const noexcept {
        return size_;
    }

private:
    template <IterableWithSize Iws>
    static FuncType make_gen(Iws&& iws) {
        return [storage = std::forward<Iws>(iws)]() -> Generator<T> {
            return [](auto& container) -> Generator<T> {
                for (auto&& x : container) {
                    if constexpr (std::is_rvalue_reference_v<T>) {
                        co_yield std::move(x);
                    } else {
                        co_yield std::forward<decltype(x)>(x);
                    }
                }
            }(const_cast<std::remove_reference_t<decltype(storage)>&>(storage));
        };
    }

    FuncType gen_;
    tsize size_;
};

template <IterableWithSize Iws>
auto gengen_val(Iws&& iws) {
    using T = std::ranges::range_value_t<Iws>;
    using tsize = std::ranges::range_size_t<Iws>;
    return RewindableGeneratorWithSize<T, tsize>{ std::forward<Iws>(iws) };
}

// Standard-gengen for read-only templates:
// Gives const Elem& (for references) or Elem (for Prvalue-views)
template <IterableWithSize Iws>
auto gengen_ref(Iws&& iws) {
    using T = std::ranges::range_const_reference_t<Iws>;
    using tsize = std::ranges::range_size_t<Iws>;
    return RewindableGeneratorWithSize<T, tsize>{ std::forward<Iws>(iws) };
}

// Mutable templates (e.g. unique_ptr out-parameters):
template <IterableWithSize Iws>
auto gengen_mut(Iws&& iws) {
    using T = std::ranges::range_reference_t<Iws>;
    using tsize = std::ranges::range_size_t<Iws>;
    return RewindableGeneratorWithSize<T, tsize>{ std::forward<Iws>(iws) };
}

} // namespace Mlib
