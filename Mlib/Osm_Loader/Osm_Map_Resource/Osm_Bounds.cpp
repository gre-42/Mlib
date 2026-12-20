#include "Osm_Bounds.hpp"
#include <Mlib/Geography/Geographic_Coordinates.hpp>

using namespace Mlib;

OsmBounds::OsmBounds(double scale)
    : scale_{ scale }
    , lat_lon_aabb_{ AxisAlignedBoundingBox<double, 2>::empty() }
    , result_obtained_{ false }
    , normalized_points_{ ScaleMode::NONE, OffsetMode::CENTERED }
{}

void OsmBounds::extend(const AxisAlignedBoundingBox<double, 2>& aabb)
{
    if (result_obtained_) {
        auto old_aabb = lat_lon_aabb_;
        lat_lon_aabb_.extend(aabb);
        if (!(lat_lon_aabb_ == old_aabb)) {
            throw std::runtime_error("OSM bounds extended after results were obtained");
        }
    } else {
        lat_lon_aabb_.extend(aabb);
    }
    if (normalization_matrix_.has_value()) {
        linfo() << "merged bounds";
        linfo() << "min lat " << std::setprecision(18) << lat_lon_aabb_.min(0);
        linfo() << "min lon " << std::setprecision(18) << lat_lon_aabb_.min(1);
        linfo() << "max lat " << std::setprecision(18) << lat_lon_aabb_.max(0);
        linfo() << "max lon " << std::setprecision(18) << lat_lon_aabb_.max(1);
    }
    auto coords_ref = lat_lon_aabb_.center();
    // auto m = latitude_longitude_2_meters_mapping(
    //     coords_ref(0),
    //     coords_ref(1)).pre_scaled(scale_);
    // FixedArray<double, 2> min = m.transform(lat_lon_aabb_.min);
    // FixedArray<double, 2> max = m.transform(lat_lon_aabb_.max);
    // // Scale converts from meters to e.g. kilometers
    // normalized_points_.set_min(min);
    // normalized_points_.set_max(max);
    // normalization_matrix_ = normalized_points_.normalization_matrix() * m;
    normalization_matrix_.emplace(coords_ref, scale_);
    normalized_points_.set_min(normalization_matrix_->transform(lat_lon_aabb_.min));
    normalized_points_.set_max(normalization_matrix_->transform(lat_lon_aabb_.max));
}

const NormalizedPointsFixed<double>& OsmBounds::normalized_points() const {
    if (!normalization_matrix_.has_value()) {
        throw std::runtime_error("Normalization-matrix undefined. Bounds-section missing?");
    }
    result_obtained_ = true;
    return normalized_points_;
}

const EquirectangularProjection& OsmBounds::normalization_matrix() const {
    if (!normalization_matrix_.has_value()) {
        throw std::runtime_error("Normalization-matrix undefined. Bounds-section missing?");
    }
    result_obtained_ = true;
    return *normalization_matrix_;
}

AxisAlignedBoundingBox<double, 2> OsmBounds::global_meters_aabb(
    const EquirectangularProjection& proj) const
{
    return AxisAlignedBoundingBox<double, 2>::from_min_max(
        proj.transform(lat_lon_aabb_.min),
        proj.transform(lat_lon_aabb_.max));
}
