#include "resinforge/core/printer.hpp"

#include <algorithm>
#include <cmath>

namespace resinforge::core {

double PrinterProfile::pixelWidthUm() const
{
    return resolutionX > 0 ? screenWidthMm * 1000.0 / resolutionX : 0.0;
}

double PrinterProfile::pixelDepthUm() const
{
    return resolutionY > 0 ? screenDepthMm * 1000.0 / resolutionY : 0.0;
}

std::vector<FieldError> PrinterProfile::validate() const
{
    using namespace printer_limits;
    std::vector<FieldError> errors;
    auto res = [&](const char* field, int v) {
        if (v < kMinResolution || v > kMaxResolution) {
            errors.push_back({field, "must be between 1 and 32768 px"});
        }
    };
    auto size = [&](const char* field, double v) {
        if (!std::isfinite(v) || v < kMinSizeMm || v > kMaxSizeMm) {
            errors.push_back({field, "must be between 1 and 1000 mm"});
        }
    };
    if (name.find_first_not_of(" \t") == std::string::npos) {
        errors.push_back({"name", "must not be empty"});
    }
    res("resolutionX", resolutionX);
    res("resolutionY", resolutionY);
    size("screenWidthMm", screenWidthMm);
    size("screenDepthMm", screenDepthMm);
    size("buildHeightMm", buildHeightMm);
    if (outputFormat.empty()) {
        errors.push_back({"outputFormat", "must not be empty"});
    }
    return errors;
}

bool PrinterProfile::sameGeometry(const PrinterProfile& o) const
{
    return resolutionX == o.resolutionX && resolutionY == o.resolutionY && screenWidthMm == o.screenWidthMm &&
           screenDepthMm == o.screenDepthMm && buildHeightMm == o.buildHeightMm && mirrorX == o.mirrorX &&
           mirrorY == o.mirrorY && orientation == o.orientation && outputFormat == o.outputFormat;
}

PrinterProfile photonMono4K()
{
    PrinterProfile p;
    p.name = "Anycubic Photon Mono 4K";
    p.vendor = "Anycubic";
    p.model = "Photon Mono 4K";
    p.resolutionX = 3840;
    p.resolutionY = 2400;
    p.screenWidthMm = 134.4;
    p.screenDepthMm = 84.0;
    p.buildHeightMm = 165.0;
    p.outputFormat = "pwma";
    p.mirrorX = true; // as PrusaSlicer's Anycubic profiles (raster row 0 = max Y, then mirror X)
    // .pwma 515/516 has one "wait time before cure" for all layers, and no retract distances: the platform comes
    // back the way it went up (second stage fast, then the first stage's distance slowly).
    p.unsupportedResinFields = {{"bottomLightOffS", "normalLightOffS"},
                                {"bottomRetract2HeightMm", "bottomLiftHeightMm"},
                                {"normalRetract2HeightMm", "normalLiftHeightMm"}};
    return p;
}

bool PrinterProfile::supportsResinField(std::string_view key) const
{
    return unsupportedResinFields.find(std::string(key)) == unsupportedResinFields.end();
}

const std::vector<std::string>& knownOutputFormats()
{
    static const std::vector<std::string> formats{"pwma"};
    return formats;
}

} // namespace resinforge::core
