#pragma once
#include <cstddef>

namespace Mlib {

struct NodesAndWays;
template <class TDir, class TPos, size_t n>
class TransformationMatrix;

void transform_osm_nodes(
    NodesAndWays& naws,
    const TransformationMatrix<double, double, 2>& trafo);

}
