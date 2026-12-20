#pragma once
#include <Mlib/Math/Fixed_Math.hpp>
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>

namespace Mlib {

class ScaledWebMercator {
public:
    static ScaledWebMercator origin();

    ScaledWebMercator(const FixedArray<double, 2>& lat_lon_ref, double scale = 1.0);

    // (lat°, lon°) -> (x_east, y_north) in meters (or scaled units)
    FixedArray<double, 2> transform(const FixedArray<double, 2>& lat_lon) const;

    // (x_east, y_north) meters -> (lat°, lon°)
    FixedArray<double, 2> itransform(const FixedArray<double, 2>& meters) const;

    template <class Archive>
    void serialize(Archive& archiver) {
        SafeArchiver archive{archiver};
        archive(origin_x_);
        archive(origin_y_);
        archive(scale_factor_);
    }
private:
    double origin_x_;
    double origin_y_;
    double scale_factor_;
};

class EquirectangularProjection {
public:
    static EquirectangularProjection origin();

    EquirectangularProjection(const FixedArray<double, 2>& lat_lon_ref, double scale = 1.0);

    // (lat°, lon°) -> (x_east, y_north) in meters (or scaled units)
    FixedArray<double, 2> transform(const FixedArray<double, 2>& lat_lon) const;

    // (x_east, y_north) meters -> (lat°, lon°)
    FixedArray<double, 2> itransform(const FixedArray<double, 2>& meters) const;

    template <class Archive>
    void serialize(Archive& archiver) {
        SafeArchiver archive{archiver};
        archive(trafo_);
        archive(itrafo_);
    }
private:
    TransformationMatrix<double, double, 2> trafo_;
    TransformationMatrix<double, double, 2> itrafo_;
};

class GeographicMapping {
public:
    static GeographicMapping origin();
    GeographicMapping(const EquirectangularProjection& proj, const TransformationMatrix<double, double, 3>& trafo);
    FixedArray<double, 3> transform(const FixedArray<double, 3>& lat_lon_height) const;
    FixedArray<double, 3> itransform(const FixedArray<double, 3>& meters) const;

    template <class Archive>
    void serialize(Archive& archiver) {
        SafeArchiver archive{archiver};
        archive(proj_);
        archive(trafo_);
    }
private:
    EquirectangularProjection proj_;
    TransformationMatrix<double, double, 3> trafo_;
};

}
