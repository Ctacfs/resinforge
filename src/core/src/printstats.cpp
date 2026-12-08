#include "resinforge/core/printstats.hpp"

#include <algorithm>

namespace resinforge::core {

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
    for (const std::string& key : printer.unsupportedResinFields) {
        const ResinNumberField* f = findResinNumberField(key);
        const char* fallback = resinFieldFallback(key);
        const ResinNumberField* to = fallback ? findResinNumberField(fallback) : nullptr;
        if (f && to) {
            f->set(r, to->get(r));
        }
    }
    return r;
}

std::vector<double> elapsedSeconds(const ResinProfile& r, int layers)
{
    std::vector<double> out;
    out.reserve(std::size_t(std::max(layers, 0)));
    double total = 0;
    for (int i = 0; i < layers; ++i) {
        const bool bottom = i < r.bottomLayers;
        const double lift = bottom ? r.bottomLiftHeightMm : r.normalLiftHeightMm;
        const double liftSpeed = bottom ? r.bottomLiftSpeedMmS : r.normalLiftSpeedMmS;
        const double lightOff = bottom ? r.bottomLightOffS : r.normalLightOffS;
        total += layerExposure(r, i) + lightOff + lift / liftSpeed + lift / r.retractSpeedMmS;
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

} // namespace resinforge::core
