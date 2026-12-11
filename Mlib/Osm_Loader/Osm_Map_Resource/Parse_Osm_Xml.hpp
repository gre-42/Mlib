#pragma once
#include <Mlib/Array/Fixed_Array.hpp>
#include <Mlib/Geometry/Coordinates/Normalized_Points_Fixed.hpp>
#include <Mlib/Geometry/Primitives/Axis_Aligned_Bounding_Box.hpp>
#include <map>
#include <optional>
#include <string>

namespace Mlib {

template <class TDir, class TPos, size_t n>
class TransformationMatrix;

struct Node;
struct Way;
struct Relation;

enum class NodeOutOfBoundsBehavior {
    IGNORE,
    THROW
};

enum class LayerRole {
    GLOBAL,
    REGION
};

class OsmBounds {
public:
    explicit OsmBounds(double scale);
    void extend(const AxisAlignedBoundingBox<double, 2>& aabb);
    const NormalizedPointsFixed<double>& normalized_points() const;
    const TransformationMatrix<double, double, 2>& normalization_matrix() const;
    inline const AxisAlignedBoundingBox<double, 2>& aabb() const {
        return bounds_merged_;
    }
    inline double scale() const {
        return scale_;
    }
private:
    double scale_;
    AxisAlignedBoundingBox<double, 2> bounds_merged_;
    mutable bool result_obtained_;
    std::optional<TransformationMatrix<double, double, 2>> normalization_matrix_;
    NormalizedPointsFixed<double> normalized_points_;
};

void parse_osm_xml(
    const std::string& filename,
    OsmBounds& bounds,
    std::map<std::string, Node>& nodes,
    std::map<std::string, Way>& ways,
    std::map<std::string, Relation>& relations,
    NodeOutOfBoundsBehavior node_out_of_bounds_behavior,
    LayerRole layer_role,
    const TransformationMatrix<double, double, 2>& layer_transform,
    const std::string& layer_prefix);

}
