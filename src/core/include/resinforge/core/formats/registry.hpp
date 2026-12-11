#pragma once

// Output format registry: every printer file format ResinForge can write, grouped in families with one writer each.
// Export, the printer manager's format list, profile validation and PrusaSlicer import look formats up here only.

#include "resinforge/core/printer.hpp"
#include "resinforge/core/printstats.hpp"
#include "resinforge/core/resin.hpp"
#include "resinforge/core/slicer.hpp"

#include <cstdint>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace resinforge::core::formats {

struct FormatInfo
{
    std::string id;       // file extension without the dot, lower case
    std::string printers; // printers using the format, for the UI
    std::string family;   // e.g. "anycubic"
    std::vector<std::uint32_t> versions; // ascending
    std::uint32_t defaultVersion = 0;
    bool experimental = true; // not tested on the printer
};

struct ExportRequest
{
    const SliceResult* layers = nullptr;
    ResinProfile resin;
    PrinterProfile printer;
    PrintStats stats;
    std::uint32_t version = 0;   // a version of the format (see versionFor)
    std::string softwareVersion; // written where the format records the slicer
};

class FormatWriter
{
public:
    virtual ~FormatWriter() = default;
    // Encodes the whole file into `out` (previews included). Returns an error message, or nullopt on success;
    // "cancelled" when `stop` is requested. progress->layersDone counts encoded layers.
    virtual std::optional<std::string> write(const FormatInfo& format, const ExportRequest& request,
                                             std::vector<std::uint8_t>& out, SliceProgress* progress,
                                             std::stop_token stop) const = 0;
};

// All registered formats, in UI order.
const std::vector<FormatInfo>& outputFormats();
// The format with this id (case-insensitive, without a dot), or nullptr.
const FormatInfo* findFormat(std::string_view id);
// The writer of the format's family.
const FormatWriter& writerFor(const FormatInfo& format);
// The profile's file version when set, else the format's default.
std::uint32_t versionFor(const FormatInfo& format, const PrinterProfile& printer);
// Whether the format can be written in this version.
bool supportsVersion(const FormatInfo& format, std::uint32_t version);

} // namespace resinforge::core::formats
