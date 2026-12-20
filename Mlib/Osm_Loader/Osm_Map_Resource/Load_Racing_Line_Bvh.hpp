#pragma once
#include <string>

namespace Mlib {

class RacingLineBvh;
class EquirectangularProjection;

void load_racing_line_bvh(
    const std::string& filename,
    const EquirectangularProjection& normalization_matrix,
    RacingLineBvh& racing_line_bvh);

}
