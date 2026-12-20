#pragma once
#include <Mlib/Geography/Scaled_Web_Mercator.hpp>
#include <Mlib/Geometry/Coordinates/Normalized_Points_Fixed.hpp>
#include <Mlib/Geometry/Primitives/Axis_Aligned_Bounding_Box.hpp>

namespace Mlib {

class OsmBounds {
public:
    explicit OsmBounds(double scale);
    void extend(const AxisAlignedBoundingBox<double, 2>& aabb);
    const NormalizedPointsFixed<double>& normalized_points() const;
    const EquirectangularProjection& normalization_matrix() const;
    inline const AxisAlignedBoundingBox<double, 2>& lat_lon_aabb() const {
        return lat_lon_aabb_;
    }
    inline const AxisAlignedBoundingBox<double, 2>& local_meters_aabb() const {
        return normalized_points_.aabb();
    }
    AxisAlignedBoundingBox<double, 2> global_meters_aabb(
        const EquirectangularProjection& proj) const;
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
    std::optional<EquirectangularProjection> normalization_matrix_;
    NormalizedPointsFixed<double> normalized_points_;
};

}
