#pragma once
#include <Mlib/Iterator/Generator.hpp>
#include <concepts>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

namespace Mlib {

// Public interface for own multi-pass implementations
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

// Internal adapter implementation for arbitrary std::ranges::sized_range
template <class Storage, class T>
class ContainerForwardRange final : public IForwardRange<T> {
public:
    template <class S>
    explicit ContainerForwardRange(S&& s)
        : storage_{ std::forward<S>(s) }
    {}

    Generator<T> iterable() override {
        return [](auto& container) -> Generator<T> {
            for (auto&& x : container) {
                if constexpr (std::is_rvalue_reference_v<T>) {
                    co_yield std::move(x);
                } else {
                    co_yield std::forward<decltype(x)>(x);
                }
            }
        }(storage_);
    }

private:
    Storage storage_;
};

} // namespace detail

// Value wrapper: Contains multi-pass generator + immutable size
template <class T, class tsize>
class SizedForwardRange {
public:
    using Interface = IForwardRange<T>;

    SizedForwardRange()
        : size_{ 0 }
        , model_{ nullptr }
    {}

    // Constructor for arbitrary sized_ranges (implicit convertion at function calls)
    template <std::ranges::sized_range R>
        requires (!detail::is_sized_forward_range_v<std::remove_cvref_t<R>>) &&
                 (!std::derived_from<std::remove_cvref_t<R>, Interface>) &&
                 detail::YieldableAs<R, T>
    SizedForwardRange(R&& r)
        : size_{ static_cast<tsize>(std::ranges::size(r)) }
        , model_{ std::make_unique<detail::ContainerForwardRange<R, T>>(std::forward<R>(r)) }
    {}

    // Constructor for own subclasses of IForwardRange<T> + explicit size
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

template <std::ranges::sized_range R>
auto as_sized_forward_range_val(R&& r) {
    using T = std::ranges::range_value_t<R>;
    using tsize = std::ranges::range_size_t<R>;
    return SizedForwardRange<T, tsize>{ std::forward<R>(r) };
}

// Gives const Elem& (for references) or Elem (for Prvalue-views)
template <std::ranges::sized_range R>
auto as_sized_forward_range_ref(R&& r) {
    using T = std::ranges::range_const_reference_t<R>;
    using tsize = std::ranges::range_size_t<R>;
    return SizedForwardRange<T, tsize>{ std::forward<R>(r) };
}

// Mutable templates (e.g. unique_ptr out-parameters):
template <std::ranges::sized_range R>
auto as_sized_forward_range_mut(R&& r) {
    using T = std::ranges::range_reference_t<R>;
    using tsize = std::ranges::range_size_t<R>;
    return SizedForwardRange<T, tsize>{ std::forward<R>(r) };
}

} // namespace Mlib
