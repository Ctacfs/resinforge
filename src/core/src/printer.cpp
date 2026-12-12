#include "resintinker/core/printer.hpp"

#include "resintinker/core/formats/registry.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace resintinker::core {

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
    } else if (formatVersion != 0) {
        // An unregistered format is not an error (the profile may be for a newer ResinTinker): export refuses it.
        if (const formats::FormatInfo* f = formats::findFormat(outputFormat);
            f && !formats::supportsVersion(*f, formatVersion)) {
            std::string list;
            for (const std::uint32_t v : f->versions) {
                list += (list.empty() ? "" : ", ") + std::to_string(v);
            }
            errors.push_back({"formatVersion", "." + f->id + " supports versions " + list});
        }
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
    static const std::vector<std::string> ids = [] {
        std::vector<std::string> out;
        for (const formats::FormatInfo& f : formats::outputFormats()) {
            out.push_back(f.id);
        }
        return out;
    }();
    return ids;
}

const std::vector<BuiltinPrinter>& builtinPrinters()
{
    // Screen, resolution, build height and format from UVtools' PrusaSlicer printer profiles
    // (https://github.com/sn4k3/UVtools/tree/master/PrusaSlicer/printer, AGPL-3.0-or-later, (c) Tiago Conceição).
    // All mirror X, landscape, with the Mono 4K's unsupported resin options (same container rules).
    struct Row
    {
        const char* model;
        int rx, ry;
        double w, d, h;
        const char* format;
    };
    static const Row rows[] = {
        {"Photon Mono", 1620, 2560, 82.62, 130.56, 165, "pwmo"},
        {"Photon Mono SE", 1620, 2560, 82.62, 130.56, 160, "pwms"},
        {"Photon Mono SQ", 2400, 2560, 120, 128, 200, "pmsq"},
        {"Photon Mono X", 3840, 2400, 192, 120, 245, "pwmx"},
        {"Photon Mono X2", 4096, 2560, 196.61, 122.88, 200, "pmx2"},
        {"Photon Mono X 6K", 5760, 3600, 198.15, 123.84, 245, "pwmb"},
        {"Photon Mono X 6Ks", 5760, 3600, 195.84, 122.4, 200, "px6s"},
        {"Photon Mono 2", 4096, 2560, 143.36, 89.6, 165, "pm3n"},
        {"Photon Mono 4", 9024, 5120, 153.408, 87.04, 165, "pm4n"},
        {"Photon M3", 4096, 2560, 163.84, 102.4, 180, "pm3"},
        {"Photon M3 Plus", 5760, 3600, 198.15, 123.84, 245, "pwmb"},
        {"Photon M3 Max", 6480, 3600, 298.08, 165.6, 300, "pm3m"},
        {"Photon M3 Premium", 7680, 4320, 218.88, 123.12, 250, "pm3r"},
        {"Photon Mono M5", 11520, 5120, 218.88, 122.88, 200, "pm5"},
        {"Photon Mono M5s", 11520, 5120, 218.88, 122.88, 200, "pm5s"},
        {"Photon Mono M5s Pro", 13312, 5120, 223.642, 126.976, 200, "m5sp"},
        {"Photon Ultra", 1280, 720, 102.4, 57.6, 165, "dlp"},
        {"Photon D2", 2560, 1440, 130.56, 73.44, 165, "dl2p"},
    };
    static const std::vector<BuiltinPrinter> list = [] {
        std::vector<BuiltinPrinter> out;
        out.push_back({"builtin:anycubic-photon-mono-4k", photonMono4K(), false});
        for (const Row& r : rows) {
            PrinterProfile p = photonMono4K();
            p.model = r.model;
            p.name = std::string("Anycubic ") + r.model;
            p.resolutionX = r.rx;
            p.resolutionY = r.ry;
            p.screenWidthMm = r.w;
            p.screenDepthMm = r.d;
            p.buildHeightMm = r.h;
            p.outputFormat = r.format;
            std::string slug;
            for (const char c : std::string(r.model)) {
                slug += c == ' ' ? '-' : char(std::tolower(static_cast<unsigned char>(c)));
            }
            out.push_back({"builtin:anycubic-" + slug, p, true});
        }
        // Elegoo Mars 2 Pro (UVtools' PrusaSlicer profile): CTB; the file version decides the unsupported options.
        PrinterProfile mars;
        mars.name = "Elegoo Mars 2 Pro";
        mars.vendor = "Elegoo";
        mars.model = "Mars 2 Pro";
        mars.resolutionX = 1620;
        mars.resolutionY = 2560;
        mars.screenWidthMm = 82.62;
        mars.screenDepthMm = 130.56;
        mars.buildHeightMm = 160;
        mars.mirrorX = true;
        mars.outputFormat = "ctb";
        out.push_back({"builtin:elegoo-mars-2-pro", mars, true});
        return out;
    }();
    return list;
}

} // namespace resintinker::core
