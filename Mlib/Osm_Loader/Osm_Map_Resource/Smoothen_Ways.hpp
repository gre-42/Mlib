#pragma once

namespace Mlib {

struct NodesAndWays;
struct OsmResourceConfig;

NodesAndWays smoothen_ways(
    const NodesAndWays& naws,
    const OsmResourceConfig& config);

}
