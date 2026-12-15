#pragma once
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <iosfwd>

namespace Mlib {

template <class T, size_t n>
class TranslationMatrix {
public:
    explicit TranslationMatrix(const FixedArray<T, n>& t)
        : t(t)
    {}
    FixedArray<T, n> t;
};

template <class TData, size_t n>
class LeftArray {
public:
    using dense_array_tag = void;
    using dense_fixed_array_tag = void;
    using value_type = TData;
    using A = FixedArray<TData, n+1, n+1>;
    LeftArray(const A& a)
        : a_{ a }
    {}
    const TData& operator () (size_t r, size_t c) const {
        return a_(r, c);
    }
    static consteval size_t ndim() {
        return A::ndim();
    }
    static consteval FixedArrayShape<n+1, n> shape() {
        return {};
    }
    template <size_t N>
    static consteval size_t static_shape() {
        return shape().template get<N>();
    }
private:
    const A& a_;
};

template <class T, size_t n>
FixedArray<T, n+1, n+1> operator * (const FixedArray<T, n+1, n+1>& a, const TranslationMatrix<T, n>& b) {
    auto result = a;
    auto Rb = dot1d(LeftArray<T, n>{a}, b.t);
    for (size_t i = 0; i <= n; ++i) {
        result(i, n) += Rb(i);
    }
    return result;
}

template <class TDir, class TPos, size_t n>
TransformationMatrix<TDir, TPos, n> operator * (const TransformationMatrix<TDir, TPos, n>& a, const TranslationMatrix<TPos, n>& b) {
    return TransformationMatrix<TDir, TPos, n>{a.R, a.transform(b.t)};
}

template <class TDir, class TPos, size_t n>
TransformationMatrix<TDir, TPos, n> operator * (const TranslationMatrix<TPos, n>& a, const TransformationMatrix<TDir, TPos, n>& b) {
    return TransformationMatrix<TDir, TPos, n>{b.R, a.t + b.t};
}

template <class TPos, size_t n>
TranslationMatrix<TPos, n> operator * (const TranslationMatrix<TPos, n>& a, const TranslationMatrix<TPos, n>& b) {
    return TranslationMatrix<TPos, n>{a.t + b.t};
}

template <class TPos, size_t n>
std::ostream& operator << (std::ostream& ostr, const TranslationMatrix<TPos, n>& t) {
    ostr << t.t;
    return ostr;
}

}
