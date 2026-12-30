#include "Add_Trees_To_Forest_Outlines.hpp"
#include <Mlib/Geometry/Angle/Angle.hpp>
#include <Mlib/Math/Lerp.hpp>
#include <Mlib/Memory/Float_To_Integral.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Compute_Area.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Ground_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Osm_Map_Resource_Helpers.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Parking_Car_Bvh.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Steiner_Point_Info.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Street_Bvh_2d.hpp>
#include <Mlib/Scene_Graph/Resources/Batch_Resource_Instantiator.hpp>
#include <Mlib/Scene_Graph/Resources/Parsed_Resource_Name.hpp>
#include <Mlib/Scene_Graph/Resources/Sampler/Triangle_Sampler/Resource_Name_Cycle.hpp>
#include <Mlib/Stats/Fast_Random_Number_Generators.hpp>
#include <Mlib/Stats/Linspace.hpp>
#include <Mlib/Stats/N_Random_Numbers.hpp>

using namespace Mlib;

class ModelStencil {
public:
    virtual bool matches(const Way& way) const = 0;
    virtual double sign(const Way& way) const = 0;
    virtual void sample(double len, const std::function<void(double)>& op) = 0;
    virtual void draw(
        const FixedArray<CompressedScenePos, 2>& p,
        CompressedScenePos height,
        double transverse_distance,
        float yangle) = 0;
};

class TreeStencil: public ModelStencil {
public:
    explicit TreeStencil(
        BatchResourceInstantiator& bri,
        ResourceNameCycle& rnc,
        const std::map<std::string, Node>& nodes,
        double longitudinal_distance,
        double scale)
        : bri_{bri}
        , rnc_{rnc}
        , nodes_{nodes}
        , longitudinal_distance_{longitudinal_distance}
        , scale_{scale}
    {}
    virtual bool matches(const Way& way) const override {
        return way.tags.contains("landuse", "forest") ||
               way.tags.contains("natural", "wood");
    }
    virtual double sign(const Way& way) const override {
        return Mlib::sign(compute_area_clockwise(way.nd, nodes_, scale_));
    }
    virtual void sample(double len, const std::function<void(double)>& op) override {
        n_random_numbers(
            len / (longitudinal_distance_ * scale_),
            na_rng_,
            [&](){op(na_rng_());});
    }
    virtual void draw(
        const FixedArray<CompressedScenePos, 2>& p,
        CompressedScenePos height,
        double transverse_distance,
        float yangle) override
    {
        if (auto prn = rnc_.try_multiple_times(10); prn != nullptr) {
            bri_.add_parsed_resource_name(p, height, *prn, yangle, scale_rng_());
        }
    }
private:
    BatchResourceInstantiator& bri_;
    ResourceNameCycle& rnc_;
    const std::map<std::string, Node>& nodes_;
    FastUniformRandomNumberGenerator<double> na_rng_{ 0 };
    FastNormalRandomNumberGenerator<float> scale_rng_{ 0, 1.f, 0.2f };
    double longitudinal_distance_;
    double scale_;
};

class ParkingCarsStencil: public ModelStencil {
public:
    explicit ParkingCarsStencil(
        BatchResourceInstantiator& bri,
        ResourceNameCycle& rnc,
        double longitudinal_distance,
        double scale)
        : bri_{bri}
        , rnc_{rnc}
        , longitudinal_distance_{longitudinal_distance}
        , scale_{scale}
    {}
    virtual bool matches(const Way& way) const override {
        return way.tags.contains("service", "parking_aisle");
    }
    virtual double sign(const Way& way) const override {
        return 1.;
    }
    virtual void sample(double len, const std::function<void(double)>& op) override {
        auto n = float_to_integral<size_t>(std::floor(len / (longitudinal_distance_ * scale_)) + 1);
        for (auto aa : Linspace{0., 1., n}) {
            op(aa);
        }
    }
    virtual void draw(
        const FixedArray<CompressedScenePos, 2>& p,
        CompressedScenePos height,
        double transverse_distance,
        float yangle) override
    {
        if (auto prn = rnc_.try_multiple_times(10); prn != nullptr) {
            bri_.add_parsed_resource_name(
                p,
                height,
                *prn,
                transverse_distance > 0
                    ? yangle
                    : normalized_radians(yangle + float(M_PI)),
                1.f);   // scale
        }
    }
private:
    BatchResourceInstantiator& bri_;
    ResourceNameCycle& rnc_;
    double longitudinal_distance_;
    double scale_;
};

void add_models_to_ways(
    ModelStencil& stencil,
    // std::list<SteinerPointInfo>& steiner_points,
    double min_dist_to_road,
    double min_dist_to_parking_car,
    const StreetBvh2d& street_bvh,
    ParkingCarBvh& parking_car_bvh,
    const GroundBvh& ground_bvh,
    const std::map<std::string, Node>& nodes,
    const std::map<std::string, Way>& ways,
    const std::vector<double>& transverse_distances,
    double scale)
{
    if (std::isinf(min_dist_to_road)) {
        throw std::runtime_error("min_dist_to_road is +-inf");
    }
    if (std::isinf(min_dist_to_parking_car)) {
        throw std::runtime_error("min_dist_to_parking_car is +-inf");
    }
    // size_t rid = 0;
    for (const auto& [_, w] : ways) {
        if (stencil.matches(w)) {
            double sgn = stencil.sign(w);
            for (auto it = w.nd.begin(); it != w.nd.end(); ++it) {
                auto s = it;
                ++s;
                if (s == w.nd.end()) {
                    continue;
                }
                FixedArray<double, 2> p0 = funpack(nodes.at(*it).position);
                FixedArray<double, 2> p1 = funpack(nodes.at(*s).position);
                double len = std::sqrt(sum(squared(p0 - p1)));
                FixedArray<double, 2> normal{ p0(1) - p1(1), p1(0) - p0(0) };
                normal /= len;
                float yangle = (float)std::atan2(-normal(0), normal(1));
                stencil.sample(len, [&](double aa){
                    for (const auto& transverse_distance : transverse_distances) {
                        FixedArray<CompressedScenePos, 2> p =
                            (lerp(p0, p1, aa) - transverse_distance * scale * normal * sgn)
                            .casted<CompressedScenePos>();
                        if (!std::isnan(min_dist_to_road) &&
                            street_bvh.has_neighbor(p, (CompressedScenePos)(min_dist_to_road * scale)))
                        {
                            continue;
                        }
                        if (!std::isnan(min_dist_to_parking_car) &&
                            parking_car_bvh.has_neighbor(p, (CompressedScenePos)(min_dist_to_parking_car * scale)))
                        {
                            continue;
                        }
                        CompressedScenePos height;
                        if (!ground_bvh.max_height(height, p)) {
                            continue;
                        }
                        stencil.draw(p, height, transverse_distance, yangle);
                        if (!std::isnan(min_dist_to_parking_car)) {
                            parking_car_bvh.add(p, (CompressedScenePos)min_dist_to_parking_car);
                        }
                        // object_resource_descriptors.push_back({
                        //     position: FixedArray<float, 3>{p(0), p(1), 0},
                        //     name: rnc(),
                        //     scale: rng()});
                        // if ((rid++) % 4 == 0) {
                        // steiner_points.push_back({
                        //     .position = {p(0), p(1), 0.f},
                        //     .type = SteinerPointType::FOREST_OUTLINE,
                        //     .distance_to_road = NAN});
                        // }
                    }
                });
            }
        }
    }
}

void Mlib::add_trees_to_forest_outlines(
    BatchResourceInstantiator& bri,
    // std::list<SteinerPointInfo>& steiner_points,
    ResourceNameCycle& rnc,
    double min_dist_to_road,
    const StreetBvh2d& street_bvh,
    const GroundBvh& ground_bvh,
    const std::map<std::string, Node>& nodes,
    const std::map<std::string, Way>& ways,
    double tree_distance,
    double tree_inwards_distance,
    double scale)
{
    ParkingCarBvh parking_car_bvh;
    TreeStencil ts{bri, rnc, nodes, tree_distance, scale};
    add_models_to_ways(
        ts,
        min_dist_to_road,
        NAN,    // min_dist_to_parking_car
        street_bvh,
        parking_car_bvh,
        ground_bvh,
        nodes,
        ways,
        {tree_inwards_distance},
        scale);
}

void Mlib::add_cars_to_parking_aisles(
    BatchResourceInstantiator& bri,
    // std::list<SteinerPointInfo>& steiner_points,
    ResourceNameCycle& rnc,
    double min_dist_to_road,
    double min_dist_to_parking_car,
    const StreetBvh2d& street_bvh,
    const GroundBvh& ground_bvh,
    const std::map<std::string, Node>& nodes,
    const std::map<std::string, Way>& ways,
    double car_distance,
    double car_inwards_distance,
    double scale)
{
    ParkingCarBvh parking_car_bvh;
    ParkingCarsStencil ts{bri, rnc, car_distance, scale};
    add_models_to_ways(
        ts,
        min_dist_to_road,
        min_dist_to_parking_car,
        street_bvh,
        parking_car_bvh,
        ground_bvh,
        nodes,
        ways,
        {-car_inwards_distance, car_inwards_distance},
        scale);
}
