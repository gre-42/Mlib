#pragma once
#include <Mlib/Initialization/Default_Uninitialized.hpp>
#include <Mlib/Math/Fixed_Rodrigues.hpp>
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <Mlib/Os/Io/Safe_Archiver.hpp>

namespace Mlib {

template <class TRotation, class TPos, size_t tsize>
class OffsetAndTaitBryanAngles {
public:
    static OffsetAndTaitBryanAngles identity() {
        return OffsetAndTaitBryanAngles{
            fixed_zeros<TRotation>(),
            fixed_zeros<TPos>()};
    };
    OffsetAndTaitBryanAngles(Uninitialized)
        : rotation{ uninitialized }
        , position{ uninitialized }
    {}
    OffsetAndTaitBryanAngles(
        const FixedArray<TRotation, tsize>& rotation,
        const FixedArray<TPos, tsize>& position)
        : rotation{ rotation }
        , position{ position }
    {}
    OffsetAndTaitBryanAngles(
        const FixedArray<TRotation, tsize, tsize>& rotation,
        const FixedArray<TPos, tsize>& position)
        : rotation{ matrix_2_tait_bryan_angles(rotation) }
        , position{ position }
    {}

    TransformationMatrix<TRotation, TPos, tsize> to_matrix(
        const FixedArray<size_t, 3>& indices = {(size_t)0, (size_t)1, (size_t)2}) const
    {
        return TransformationMatrix<TRotation, TPos, tsize>{
            tait_bryan_angles_2_matrix(rotation, indices),
            position};
    }

    FixedArray<TRotation, tsize> rotation;
    FixedArray<TPos, tsize> position;

    template <class Archive>
    void serialize(Archive& archiver) {
        SafeArchiver archive{archiver};
        archive(rotation);
        archive(position);
    }
};

template <class TRotation, class TPos, size_t tsize>
using UOffsetAndTaitBryanAngles = DefaultUninitialized<OffsetAndTaitBryanAngles<TRotation, TPos, tsize>>;

};
