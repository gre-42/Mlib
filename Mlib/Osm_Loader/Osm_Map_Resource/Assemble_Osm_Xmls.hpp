#pragma once

namespace Mlib {

struct OsmResourceConfig;
class OsmBounds;
struct NodesAndWays;
class BoundsBvh;

void assemble_osm_xmls(
    const OsmResourceConfig& config,
    BoundsBvh& bounds_bvh,
    OsmBounds& osm_bounds,
    NodesAndWays& naws);

}
