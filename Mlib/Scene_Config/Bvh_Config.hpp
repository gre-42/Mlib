#pragma once
#include <cstdint>

namespace Mlib {

static const size_t BVH_LEVELS_01   = 22;   //   0.1 * 2**22 = 419430.4
static const size_t BVH_LEVELS_05   = 20;   //   0.5 * 2**20 = 524288
static const size_t BVH_LEVELS_1    = 19;   //   1   * 2**19 = 524288
static const size_t BVH_LEVELS_5    = 16;   //   5   * 2**16 = 327680
static const size_t BVH_LEVELS_10   = 15;   //  10   * 2**15 = 327680
static const size_t BVH_LEVELS_100  = 12;   // 100   * 2**12 = 409600

}
