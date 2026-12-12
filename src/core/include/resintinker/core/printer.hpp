#pragma once

// Printer profile: the machine's screen geometry, build height, image transform and output format.
// Qt-free; persisted by settings/ProfileStore, imported/exported as PrusaSlicer INI by prusa_ini.hpp.

#include "resintinker/core/placement.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace resintinker::core {

enum class ImageOrientation { Landscape, Portrait };

struct FieldError
{
    std::string field;   // profile field key, e.g. "resolutionX"
    std::string message; // human-readable reason (English)
};

struct PrinterProfile
{
    std::string name;
    std::string vendor;
    std::string model;
    std::string notes;
    int resolutionX = 0;      // px
    int resolutionY = 0;      // px
    double screenWidthMm = 0; // X
    double screenDepthMm = 0; // Y
    double buildHeightMm = 0;
    bool mirrorX = false;
    bool mirrorY = false;
    ImageOrientation orientation = ImageOrientation::Landscape;
    std::string outputFormat; // e.g. "pwma"
    std::uint32_t formatVersion = 0; // file version of the output format; 0 = the format's default
    // Resin options (resin field keys) the machine or its file format cannot use, each with the resin option the
    // machine uses instead ("" = none we know); shown disabled. Everything about how the printer runs a resin lives here.
    std::map<std::string, std::string> unsupportedResinFields;
    // Keys this version does not know (from a newer profile file), written back unchanged.
    std::map<std::string, std::string> extra;

    [[nodiscard]] double pixelWidthUm() const;
    [[nodiscard]] double pixelDepthUm() const;
    [[nodiscard]] BuildVolume buildVolume() const { return {screenWidthMm, screenDepthMm, buildHeightMm}; }
    [[nodiscard]] std::vector<FieldError> validate() const;
    // Same machine parameters (ignores name and free-text fields)?
    [[nodiscard]] bool sameGeometry(const PrinterProfile& o) const;
    [[nodiscard]] bool supportsResinField(std::string_view key) const;

    bool operator==(const PrinterProfile&) const = default;
};

namespace printer_limits {
inline constexpr int kMinResolution = 1;
inline constexpr int kMaxResolution = 32768;
inline constexpr double kMinSizeMm = 1.0;
inline constexpr double kMaxSizeMm = 1000.0;
} // namespace printer_limits

// Built-in default printer; also supplies values for fields missing from imported files.
PrinterProfile photonMono4K();

// Output format ids of the format registry (formats/registry.hpp), in UI order.
const std::vector<std::string>& knownOutputFormats();

struct BuiltinPrinter
{
    std::string id; // e.g. "builtin:anycubic-photon-mono-4k"
    PrinterProfile profile;
    bool experimental = true; // not tested on the printer
};

// Built-in printer profiles (the Photon Mono 4K first: the default).
const std::vector<BuiltinPrinter>& builtinPrinters();

} // namespace resintinker::core
