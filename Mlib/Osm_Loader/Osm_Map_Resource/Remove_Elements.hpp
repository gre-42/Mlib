#pragma once

namespace Mlib {

struct NodesAndWays;

void remove_bridges(NodesAndWays& naws);
void remove_tunnels(NodesAndWays& naws);
void remove_map_outer_contour(NodesAndWays& naws);

}
