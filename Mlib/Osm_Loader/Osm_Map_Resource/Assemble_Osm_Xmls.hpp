#pragma once

namespace Mlib {

struct OsmResourceConfig;
class OsmBounds;
struct NodesAndWays;

void assemble_osm_xmls(
    const OsmResourceConfig& config,
    OsmBounds& osm_bounds,
    NodesAndWays& naws);

}
