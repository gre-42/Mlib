#pragma once
#include <Mlib/Geography/Scaled_Web_Mercator.hpp>
#include <cstddef>

namespace Mlib {

struct NodesAndWays;
class GeographicMapping;

void transform_osm_nodes(
    NodesAndWays& naws,
    const TransformationMatrix<double, double, 2>& trafo0,
    const EquirectangularProjection& trafo1);

}
