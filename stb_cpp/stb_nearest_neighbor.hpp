#pragma once
#include "stb_nearest_neighbor.hpp"
#include <cmath>
#include <stdexcept>

template <class T>
void stb_nearest_neighbor(
    T* src_data,
    int src_width,
    int src_height,
    T* dest_data,
    int dest_width,
    int dest_height,
    int nrChannels)
{
    for (int r = 0; r < dest_height; ++r) {
        int rs = (int)std::round(r * double(src_height) / dest_height);
        if ((rs < 0) || (rs >= src_height)) {
            throw std::runtime_error("Source row out of bounds");
        }
        for (int c = 0; c < dest_width; ++c) {
            int cs = (int)std::round(c * double(src_width) / dest_width);
            if ((cs < 0) || (cs >= src_width)) {
                throw std::runtime_error("Source column out of bounds");
            }
            for (int d = 0; d < nrChannels; ++d) {
                dest_data[(r * dest_width + c) * nrChannels + d] =
                    src_data[(rs * src_width + cs) * nrChannels + d];
            }
        }
    }
}
