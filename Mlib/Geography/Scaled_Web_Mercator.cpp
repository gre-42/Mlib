#include "Scaled_Web_Mercator.hpp"
#include <Mlib/Geography/Geographic_Coordinates.hpp>

using namespace Mlib;

// WGS84 Äquatorradius in Metern (Standard für EPSG:3857)
static constexpr double R_EARTH = 6378137.0;
static constexpr double DEG_TO_RAD = M_PI / 180.0;
static constexpr double RAD_TO_DEG = 180.0 / M_PI;

ScaledWebMercator ScaledWebMercator::origin() {
    return {{0., 0.}, 1.};
}

ScaledWebMercator::ScaledWebMercator(const FixedArray<double, 2>& lat_lon_ref, double scale) {
    double lat_ref_deg = lat_lon_ref(0);
    double lon_ref_deg = lat_lon_ref(1);
    double lat_rad = lat_ref_deg * DEG_TO_RAD;
    
    // Skalierungsfaktor für echte Meter am Referenzpunkt
    scale_factor_ = std::cos(lat_rad) * scale;
    
    // Ursprung im unskalierten Web-Mercator berechnen
    origin_x_ = R_EARTH * (lon_ref_deg * DEG_TO_RAD);
    origin_y_ = R_EARTH * std::log(std::tan(M_PI_4 + lat_rad * 0.5));
}

// Hin-Transformation: (lat, lon) in Grad -> (x_east, y_north) in Metern (oder skalierten Einheiten)
FixedArray<double, 2> ScaledWebMercator::transform(const FixedArray<double, 2>& lat_lon) const {
    double lat_deg = lat_lon(0);
    double lon_deg = lat_lon(1);
    double x_raw = R_EARTH * (lon_deg * DEG_TO_RAD);
    double y_raw = R_EARTH * std::log(std::tan(M_PI_4 + (lat_deg * DEG_TO_RAD) * 0.5));

    return {
        (x_raw - origin_x_) * scale_factor_, // Ost-West (X)
        (y_raw - origin_y_) * scale_factor_  // Nord-Süd (Y)
    };
}

// Rück-Transformation: (x_east, y_north) -> (lat, lon) in Grad
FixedArray<double, 2> ScaledWebMercator::itransform(const FixedArray<double, 2>& meters) const {
    double x = meters(0);
    double y = meters(1);
    double x_raw = (x / scale_factor_) + origin_x_;
    double y_raw = (y / scale_factor_) + origin_y_;

    double lon_deg = (x_raw / R_EARTH) * RAD_TO_DEG;
    double lat_deg = (2.0 * std::atan(std::exp(y_raw / R_EARTH)) - M_PI_2) * RAD_TO_DEG;

    return { lat_deg, lon_deg };
}

EquirectangularProjection EquirectangularProjection::origin() {
    return { fixed_zeros<double, 2>(), 1. };
}

EquirectangularProjection::EquirectangularProjection(const FixedArray<double, 2>& lat_lon_ref, double scale)
    : trafo_{ latitude_longitude_2_meters_mapping(lat_lon_ref(0), lat_lon_ref(1)).pre_scaled(scale) }
    , itrafo_{ uninitialized }
{
    if (!invert_t_A(trafo_.t, trafo_.R, itrafo_.t, itrafo_.R)) {
        throw std::runtime_error("Could not compute geographic mapping");
    }
}

// (lat°, lon°) -> (x_east, y_north) in meters (or scaled units)
FixedArray<double, 2> EquirectangularProjection::transform(const FixedArray<double, 2>& lat_lon) const {
    return trafo_.transform(lat_lon);
}

// (x_east, y_north) meters -> (lat°, lon°)
FixedArray<double, 2> EquirectangularProjection::itransform(const FixedArray<double, 2>& meters) const {
    return itrafo_.transform(meters);
}

GeographicMapping GeographicMapping::origin() {
    return { EquirectangularProjection::origin(), TransformationMatrix<double, double, 3>::identity() };
}

GeographicMapping::GeographicMapping(
    const EquirectangularProjection& proj,
    const TransformationMatrix<double, double, 3>& trafo)
    : proj_{ proj }
    , trafo_{ trafo }
{}

FixedArray<double, 3> GeographicMapping::transform(const FixedArray<double, 3>& lat_lon_height) const {
    auto x = proj_.transform({lat_lon_height(0), lat_lon_height(1)});
    return trafo_.transform(FixedArray<double, 3>{x(0), x(1), lat_lon_height(2)});
}

FixedArray<double, 3> GeographicMapping::itransform(const FixedArray<double, 3>& meters) const {
    auto x = trafo_.itransform(meters);
    auto lat_lon = proj_.itransform({x(0), x(1)});
    return {lat_lon(0), lat_lon(1), x(2)};
}
