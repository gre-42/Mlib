#pragma once
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <iosfwd>

namespace Mlib {

template <class T, size_t n>
class RotationMatrix {
public:
    explicit RotationMatrix(const FixedArray<T, n, n>& R)
        : R(R)
    {}
    FixedArray<T, n, n> R;
};

template <class TDir, class TPos, size_t n>
TransformationMatrix<TDir, TPos, n> operator * (const TransformationMatrix<TDir, TPos, n>& a, const RotationMatrix<TDir, n>& b) {
    return TransformationMatrix<TDir, TPos, n>{a.rotate(b.R), a.t};
}

template <class TPos, size_t n>
std::ostream& operator << (std::ostream& ostr, const RotationMatrix<TPos, n>& t) {
    ostr << t.R;
    return ostr;
}

}
