#include "resintinker/core/printstats.hpp"

#include <algorithm>

namespace resintinker::core {

double layerExposure(const ResinProfile& r, int layer)
{
    if (layer < r.bottomLayers) {
        return r.bottomExposureS;
    }
    const int t = layer - r.bottomLayers;
    if (t < r.transitionLayers) {
        const double f = double(t + 1) / double(r.transitionLayers + 1);
        return r.bottomExposureS + (r.normalExposureS - r.bottomExposureS) * f;
    }
    return r.normalExposureS;
}

ResinProfile printerAdjusted(const ResinProfile& resin, const PrinterProfile& printer)
{
    ResinProfile r = resin;
    for (const auto& [key, replacement] : printer.unsupportedResinFields) {
        const ResinNumberField* f = findResinNumberField(key);
        if (f && replacement == "=0") { // formats::kForcedZero: the file has no such value
            f->set(r, 0.0);
            continue;
        }
        const ResinNumberField* to = replacement.empty() ? nullptr : findResinNumberField(replacement);
        if (f && to) {
            f->set(r, to->get(r));
        }
    }
    return r;
}

MotionSeconds layerMotionSeconds(const ResinProfile& r, bool bottom)
{
    const double h1 = bottom ? r.bottomLiftHeightMm : r.normalLiftHeightMm;
    const double v1 = bottom ? r.bottomLiftSpeedMmS : r.normalLiftSpeedMmS;
    const double h2 = std::max(0.0, bottom ? r.bottomLift2HeightMm : r.normalLift2HeightMm);
    const double v2 = bottom ? r.bottomLift2SpeedMmS : r.normalLift2SpeedMmS;
    const double r1 = bottom ? r.bottomRetractSpeedMmS : r.retractSpeedMmS;
    const double r2 = bottom ? r.bottomRetract2SpeedMmS : r.retract2SpeedMmS;
    const double total = h1 + h2;
    const double slow = std::clamp(bottom ? r.bottomRetract2HeightMm : r.normalRetract2HeightMm, 0.0, total);
    MotionSeconds m;
    m.up = h1 / v1 + (h2 > 0 ? h2 / v2 : 0.0);
    m.down = (total - slow) / r1 + (slow > 0 ? slow / r2 : 0.0);
    return m;
}

std::vector<double> elapsedSeconds(const ResinProfile& r, int layers)
{
    std::vector<double> out;
    out.reserve(std::size_t(std::max(layers, 0)));
    double total = 0;
    for (int i = 0; i < layers; ++i) {
        const bool bottom = i < r.bottomLayers;
        const double lightOff = bottom ? r.bottomLightOffS : r.normalLightOffS;
        const MotionSeconds m = layerMotionSeconds(r, bottom);
        total += layerExposure(r, i) + lightOff + m.up + m.down;
        out.push_back(total);
    }
    return out;
}

double printSeconds(const ResinProfile& r, int layers)
{
    const auto e = elapsedSeconds(r, layers);
    return e.empty() ? 0.0 : e.back();
}

PrintStats computeStats(const ResinProfile& r, const std::vector<double>& areas, double layerHeightMm)
{
    PrintStats s;
    s.layers = int(areas.size());
    s.heightMm = double(areas.size()) * layerHeightMm;
    double volumeMm3 = 0;
    for (double a : areas) {
        volumeMm3 += a * layerHeightMm;
        s.largestAreaMm2 = std::max(s.largestAreaMm2, a);
    }
    s.volumeMl = volumeMm3 / 1000.0;
    s.printSeconds = printSeconds(r, s.layers);
    return s;
}

} // namespace resintinker::core
