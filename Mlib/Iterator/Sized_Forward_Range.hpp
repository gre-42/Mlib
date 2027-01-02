#pragma once
#include <Mlib/Iterator/Generator.hpp>
#include <Mlib/Iterator/Ranges_Polyfill.hpp>
#include <array>
#include <concepts>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

namespace Mlib {

// Force multi-pass and known size
template <class R>
concept SizedForwardRangeLike =
    std::ranges::forward_range<R> && std::ranges::sized_range<R>;

template <class T>
class IForwardRange {
public:
    virtual ~IForwardRange() = default;
    virtual Generator<T> iterable() = 0;
};

template <class T, class tsize = std::size_t>
class SizedForwardRange;

namespace detail {

template <class T>
inline constexpr bool is_sized_forward_range_v = false;

template <class T, class tsize>
inline constexpr bool is_sized_forward_range_v<SizedForwardRange<T, tsize>> = true;

template <class T>
inline constexpr bool is_mutable_ref_v =
    std::is_reference_v<T> && !std::is_const_v<std::remove_reference_t<T>>;

template <class R, class T>
concept YieldableAs =
    std::convertible_to<std::ranges::range_reference_t<R>, T> ||
    (std::is_rvalue_reference_v<T> &&
     is_mutable_ref_v<std::ranges::range_reference_t<R>> &&
     std::same_as<
         std::remove_reference_t<std::ranges::range_reference_t<R>>,
         std::remove_reference_t<T>>);

template <class View, class T>
class ContainerForwardRange final : public IForwardRange<T> {
public:
    explicit ContainerForwardRange(View v)
        : view_{ std::move(v) }
    {}

    Generator<T> iterable() override {
        return [](View& v) -> Generator<T> {
            for (auto&& x : v) {
                if constexpr (std::is_rvalue_reference_v<T>) {
                    co_yield std::move(x);
                } else {
                    co_yield std::forward<decltype(x)>(x);
                }
            }
        }(view_);
    }

private:
    View view_;
};

template <class T>
class EmptyForwardRange final : public IForwardRange<T> {
public:
    Generator<T> iterable() override {
        co_return;
    }
};

} // namespace detail

template <class T, class tsize>
class SizedForwardRange {
public:
    using Interface = IForwardRange<T>;

    SizedForwardRange()
        : size_{ 0 }
        , model_{ std::make_unique<detail::EmptyForwardRange<T>>() }
    {}

    template <SizedForwardRangeLike R>
        requires (!detail::is_sized_forward_range_v<std::remove_cvref_t<R>>) &&
                 (!std::derived_from<std::remove_cvref_t<R>, Interface>) &&
                 detail::YieldableAs<R, T> &&
                 std::ranges::viewable_range<R>
    SizedForwardRange(R&& r)
        : size_{ static_cast<tsize>(std::ranges::size(r)) }
        , model_{ std::make_unique<detail::ContainerForwardRange<std::views::all_t<R>, T>>(
              std::views::all(std::forward<R>(r))) }
    {}

    SizedForwardRange(std::unique_ptr<Interface> model, tsize size) noexcept
        : size_{ size }
        , model_{ std::move(model) }
    {}

    SizedForwardRange(SizedForwardRange&&) noexcept = default;
    SizedForwardRange& operator=(SizedForwardRange&&) noexcept = default;
    SizedForwardRange(const SizedForwardRange&) = delete;
    SizedForwardRange& operator=(const SizedForwardRange&) = delete;

    Generator<T> iterable() requires detail::is_mutable_ref_v<T> {
        return model_->iterable();
    }

    Generator<T> iterable() const requires (!detail::is_mutable_ref_v<T>) {
        return model_->iterable();
    }

    bool empty() const noexcept {
        return size_ == 0;
    }

    tsize size() const noexcept {
        return size_;
    }

private:
    tsize size_;
    std::unique_ptr<Interface> model_;
};

// Elements per value
template <SizedForwardRangeLike R>
auto as_sized_forward_range_val(R&& r) {
    using T = std::ranges::range_value_t<R>;
    using tsize = std::ranges::range_size_t<R>;
    return SizedForwardRange<T, tsize>{ std::forward<R>(r) };
}

// Gives const Elem& (for references) or Elem (for Prvalue-views)
template <SizedForwardRangeLike R>
auto as_sized_forward_range_ref(R&& r) {
    using T = polyfill::range_const_reference_t<R>;
    using tsize = std::ranges::range_size_t<R>;
    return SizedForwardRange<T, tsize>{ std::forward<R>(r) };
}

// Mutable templates (e.g. unique_ptr out-parameters):
template <SizedForwardRangeLike R>
auto as_sized_forward_range_mut(R&& r) {
    using T = std::ranges::range_reference_t<R>;
    using tsize = std::ranges::range_size_t<R>;
    return SizedForwardRange<T, tsize>{ std::forward<R>(r) };
}

// Variadic versions
template <class First, class... Rest>
    requires (std::same_as<std::remove_cvref_t<First>, std::remove_cvref_t<Rest>> && ...)
auto as_sized_forward_range_vals(First&& first, Rest&&... rest) {
    using T = std::remove_cvref_t<First>;
    return SizedForwardRange<T>{
        std::array<T, 1 + sizeof...(Rest)>{
            std::forward<First>(first),
            std::forward<Rest>(rest)...
        }
    };
}

template <class T>
auto as_sized_forward_range_vals() {
    return SizedForwardRange<T>{};
}

template <class First, class... Rest>
    requires (std::same_as<std::remove_cvref_t<First>, std::remove_cvref_t<Rest>> && ...)
auto as_sized_forward_range_refs(First&& first, Rest&&... rest) {
    using T = std::remove_cvref_t<First>;
    return SizedForwardRange<const T&>{
        std::array<std::reference_wrapper<const T>, 1 + sizeof...(Rest)>{
            std::cref(first),
            std::cref(rest)...
        }
    };
}

template <class T>
auto as_sized_forward_range_refs() {
    return SizedForwardRange<const T&>{};
}

} // namespace Mlib
