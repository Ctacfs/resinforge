#pragma once

// Print statistics from sliced layers and the resin's timing values.

#include "resintinker/core/printer.hpp"
#include "resintinker/core/resin.hpp"

#include <vector>

namespace resintinker::core {

struct PrintStats
{
    int layers = 0;
    double heightMm = 0;
    double volumeMl = 0;
    double largestAreaMm2 = 0;
    double printSeconds = 0;
};

// Exposure of layer i: bottom for i < bottomLayers, then transition layers stepping linearly from bottom to
// normal exposure (exclusive at both ends), then normal.
double layerExposure(const ResinProfile& resin, int layer);

// The resin as the printer will run it: unsupported bottom options take their normal counterpart (the statistics use
// this; the writer stores only what its format can hold).
ResinProfile printerAdjusted(const ResinProfile& resin, const PrinterProfile& printer);

// Lift (both stages up) and retract (the fast part, then retract height 2 slowly) of one layer, in seconds.
struct MotionSeconds
{
    double up = 0;
    double down = 0;
};
MotionSeconds layerMotionSeconds(const ResinProfile& r, bool bottom);

// Time at the end of each layer (exposure, light-off delay, lift + retract movement, summed up to that layer).
std::vector<double> elapsedSeconds(const ResinProfile& resin, int layers);

// Time of a print with `layers` layers: the last element of elapsedSeconds().
double printSeconds(const ResinProfile& resin, int layers);

// layerAreasMm2: lit area per layer.
PrintStats computeStats(const ResinProfile& resin, const std::vector<double>& layerAreasMm2,
                        double layerHeightMm);

} // namespace resintinker::core
