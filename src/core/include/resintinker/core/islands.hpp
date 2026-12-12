#pragma once

// Island detection on a slice result: connected lit regions of a layer that do not overlap any lit pixel of
// the previous layer (they would start printing in the air). Layer 0 is on the plate and has no islands.
// Qt-free, multi-threaded, linear in the number of image runs.

#include "resintinker/core/mathd.hpp"
#include "resintinker/core/slicer.hpp"

#include <stop_token>
#include <vector>

namespace resintinker::core {

struct Island
{
    int layer = 0;
    double z = 0;       // mm, middle of the layer
    double areaMm2 = 0; //
    int pixels = 0;     //
    Vec3d center;       // world (plate) coordinates
};

struct IslandOptions
{
    std::uint8_t threshold = 128; // a pixel counts as lit from this value (half lit with anti-aliasing)
    int minPixels = 2;            // smaller regions are ignored (anti-aliasing specks)
    int threads = 0;              // 0: hardware concurrency
};

// Islands sorted by layer (bottom first), then by x. Returns an empty list if stopped.
std::vector<Island> findIslands(const SliceResult& slice, const IslandOptions& options = {},
                                std::stop_token stop = {});

} // namespace resintinker::core
