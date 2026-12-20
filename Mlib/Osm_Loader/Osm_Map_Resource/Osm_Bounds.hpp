#pragma once
#include <Mlib/Geometry/Coordinates/Normalized_Points_Fixed.hpp>
#include <Mlib/Geometry/Primitives/Axis_Aligned_Bounding_Box.hpp>

namespace Mlib {

class OsmBounds {
public:
    explicit OsmBounds(double scale);
    void extend(const AxisAlignedBoundingBox<double, 2>& aabb);
    const NormalizedPointsFixed<double>& normalized_points() const;
    const TransformationMatrix<double, double, 2>& normalization_matrix() const;
    inline const AxisAlignedBoundingBox<double, 2>& lat_lon_aabb() const {
        return lat_lon_aabb_;
    }
    inline const AxisAlignedBoundingBox<double, 2>& meters_aabb() const {
        return normalized_points_.aabb();
    }
    inline double scale() const {
        return scale_;
    }
    inline bool empty() const {
        return !normalization_matrix_.has_value();
    }
private:
    double scale_;
    AxisAlignedBoundingBox<double, 2> lat_lon_aabb_;
    mutable bool result_obtained_;
    std::optional<TransformationMatrix<double, double, 2>> normalization_matrix_;
    NormalizedPointsFixed<double> normalized_points_;
};

}
