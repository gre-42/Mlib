#pragma once
#include <memory>
#include <type_traits>
#include <utility>

namespace Mlib {

template <class T>
class ArrowProxy {
public:
    explicit ArrowProxy(T&& value) noexcept(std::is_nothrow_move_constructible_v<T>)
        : value_(std::forward<T>(value)) 
    {}
    auto* operator->() noexcept {
        return std::addressof(value_);
    }
    const auto* operator->() const noexcept {
        return std::addressof(value_);
    }
private:
    T value_;
};

template <class TIterator, class TMapping>
class MappedIterator {
public:
    explicit MappedIterator(TIterator it, TMapping mapping)
        : it_{ std::move(it) }
        , mapping_{ std::move(mapping) }
    {}
    decltype(auto) operator*() const {
        return mapping_(*it_);
    }
    auto operator->() const {
        using ResultType = decltype(mapping_(*it_));
        if constexpr (std::is_lvalue_reference_v<ResultType>) {
            return std::addressof(mapping_(*it_));
        } else {
            return ArrowProxy<ResultType>(mapping_(*it_));
        }
    }
    MappedIterator& operator ++ () {
        ++it_;
        return *this;
    }
    bool operator == (const MappedIterator& other) const {
        return it_ == other.it_;
    }
    bool operator != (const MappedIterator& other) const {
        return it_ != other.it_;
    }
private:
    TIterator it_;
    TMapping mapping_;
};

}
