#pragma once
#include <Mlib/Initialization/Uninitialized.hpp>
#include <concepts>
#include <type_traits>
#include <utility>

namespace Mlib {

template <class T>
class DefaultUninitialized: public T {
public:
    DefaultUninitialized()
        : T(uninitialized)
    {}
    template <class... Args>
    explicit DefaultUninitialized(Args&&... v)
        : T(std::forward<Args>(v)...)
    {}
    DefaultUninitialized& operator = (const T& other) {
        T& v = *this;
        v = other;
        return *this;
    }
    DefaultUninitialized& operator = (T&& other) {
        T& v = *this;
        v = std::move(other);
        return *this;
    }
    T& base() {
        return *this;
    }
    const T& base() const {
        return *this;
    }
};

// template <class T>
//     requires ( std::is_constructible_v<T, Uninitialized> && std::is_convertible_v<T, Uninitialized> )
// static DefaultUninitialized<T> default_uninitialized_func();
// 
// template <class T>
//     requires ( !std::is_constructible_v<T, Uninitialized> || !std::is_convertible_v<T, Uninitialized> )
// static T default_uninitialized_func();
// 
// template <class T>
// using default_uninitialized_t = decltype(default_uninitialized_func<T>());

template <class T>
using default_uninitialized_t = std::conditional<
    std::is_default_constructible_v<T>,
    T,
    DefaultUninitialized<T>>::type;

// template <class T>
// using default_uninitialized_t = std::conditional<
//     std::is_constructible_v<T, Uninitialized>,
//     DefaultUninitialized<T>,
//     T>::type;

}
