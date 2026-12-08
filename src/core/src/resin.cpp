#include "resinforge/core/resin.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace resinforge::core {
namespace {

std::string lower(std::string_view s)
{
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return out;
}

std::string trimmed(std::string_view s)
{
    const auto b = s.find_first_not_of(" \t");
    if (b == std::string_view::npos) {
        return {};
    }
    return std::string(s.substr(b, s.find_last_not_of(" \t") - b + 1));
}

#define RF_DOUBLE(field)                                                                                     \
    [](const ResinProfile& p) { return p.field; }, [](ResinProfile& p, double v) { p.field = v; }
#define RF_INT(field)                                                                                        \
    [](const ResinProfile& p) { return double(p.field); },                                                   \
        [](ResinProfile& p, double v) { p.field = int(std::lround(v)); }

constexpr ResinNumberField kFields[] = {
    {"layerHeightMm", 0.01, 0.30, false, RF_DOUBLE(layerHeightMm)},
    {"antiAliasing", 1, 8, true, RF_INT(antiAliasing)},
    {"transitionLayers", 0, 100, true, RF_INT(transitionLayers)},
    {"bottomLayers", 0, 100, true, RF_INT(bottomLayers)},
    {"bottomExposureS", 0.1, 300, false, RF_DOUBLE(bottomExposureS)},
    {"bottomLightOffS", 0, 120, false, RF_DOUBLE(bottomLightOffS)},
    {"bottomLiftHeightMm", 0.5, 30, false, RF_DOUBLE(bottomLiftHeightMm)},
    {"bottomLiftSpeedMmS", 0.1, 20, false, RF_DOUBLE(bottomLiftSpeedMmS)},
    {"normalExposureS", 0.1, 300, false, RF_DOUBLE(normalExposureS)},
    {"normalLightOffS", 0, 120, false, RF_DOUBLE(normalLightOffS)},
    {"normalLiftHeightMm", 0.5, 30, false, RF_DOUBLE(normalLiftHeightMm)},
    {"normalLiftSpeedMmS", 0.1, 20, false, RF_DOUBLE(normalLiftSpeedMmS)},
    {"retractSpeedMmS", 0.1, 20, false, RF_DOUBLE(retractSpeedMmS)},
    {"xyCompensationMm", -0.5, 0.5, false, RF_DOUBLE(xyCompensationMm)},
    {"elephantFootMm", 0, 1.0, false, RF_DOUBLE(elephantFootMm)},
};

#undef RF_DOUBLE
#undef RF_INT

std::string number(double v)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

} // namespace

const char* resinFieldFallback(std::string_view key)
{
    if (key == "bottomLightOffS") {
        return "normalLightOffS";
    }
    if (key == "bottomLiftHeightMm") {
        return "normalLiftHeightMm";
    }
    if (key == "bottomLiftSpeedMmS") {
        return "normalLiftSpeedMmS";
    }
    return nullptr;
}

std::span<const ResinNumberField> resinNumberFields()
{
    return kFields;
}

const ResinNumberField* findResinNumberField(std::string_view key)
{
    for (const auto& f : kFields) {
        if (key == f.key) {
            return &f;
        }
    }
    return nullptr;
}

std::vector<FieldError> ResinProfile::validate() const
{
    std::vector<FieldError> errors;
    if (trimmed(name).empty()) {
        errors.push_back({"name", "must not be empty"});
    }
    for (const auto& f : kFields) {
        const double v = f.get(*this);
        const bool bad = !std::isfinite(v) || v < f.min || v > f.max || (f.integer && v != std::floor(v));
        if (bad) {
            errors.push_back({f.key, "must be between " + number(f.min) + " and " + number(f.max)});
        }
    }
    if (antiAliasing != 1 && antiAliasing != 2 && antiAliasing != 4 && antiAliasing != 8) {
        if (std::none_of(errors.begin(), errors.end(),
                         [](const FieldError& e) { return e.field == "antiAliasing"; })) {
            errors.push_back({"antiAliasing", "must be 1, 2, 4 or 8"});
        }
    }
    return errors;
}

bool ResinProfile::isBestFor(const PrinterProfile& printer) const
{
    const std::string n = lower(trimmed(printer.name)), m = lower(trimmed(printer.model));
    return std::any_of(bestFor.begin(), bestFor.end(), [&](const std::string& b) {
        const std::string x = lower(trimmed(b));
        return !x.empty() && (x == n || x == m);
    });
}

ResinProfile genericMono4KResin()
{
    ResinProfile r; // the member defaults are the generic values
    r.name = "Generic Standard Resin @ Mono 4K 0.05";
    r.vendor = "Generic";
    r.materialType = "Standard";
    r.colour = "#808080";
    r.notes = "Conservative starting values. Calibrate the exposure for your resin.";
    r.bestFor = {photonMono4K().name};
    return r;
}

} // namespace resinforge::core
