#pragma once
#include <Mlib/Array/Array.hpp>
#include <Mlib/Array/Concepts/Dense_Array.hpp>

namespace Mlib {

template <DenseArray TArray>
Array<size_t> nonzero_ids(const TArray& a) {
    using TData = TArray::value_type;
    size_t len = 0;
    Array<size_t> result{ArrayShape{a.nelements()}.appended(a.ndim())};
    a.shape().foreach([&](const ArrayShape& s){
        if (a(s) != TData(0)) {
            result[len++] = Array<size_t>::from_shape(s);
        }
    });
    return result.reshaped(ArrayShape{len}.appended(a.ndim()));
}

}
