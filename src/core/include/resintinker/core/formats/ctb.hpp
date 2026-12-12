#pragma once

// Chitu CTB files (".ctb", file versions 2–4, 7-bit grey RLE), as written by ChiTuBox up to 1.9 for printers with a
// ChiTu board (Elegoo Mars, Phrozen, …). Ported from UVtools (https://github.com/sn4k3/UVtools,
// UVtools.Core/FileFormats/ChituboxFile.cs and CtbRleCodec.cs, AGPL-3.0-or-later, (c) Tiago Conceição). Field order,
// sizes and constants follow that implementation; layout notes in docs/formats/ctb.md.
//
// ResinTinker writes the encryption key 0 (layer data as is). The reader also undoes the seed-based XOR keystream that
// ChiTuBox applies to layer data, so files sliced by ChiTuBox can be compared. Encrypted CTB (AES, ChiTuBox 1.9+
// "CTB v4 encrypted" and v5) is not supported.

#include "resintinker/core/printer.hpp"
#include "resintinker/core/printstats.hpp"
#include "resintinker/core/resin.hpp"
#include "resintinker/core/slicer.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <vector>

namespace resintinker::core::ctb {

inline constexpr std::uint32_t kMagicCtb = 0x12FD0086;   // versions 2–3
inline constexpr std::uint32_t kMagicCtbV4 = 0x12FD0106; // versions 4–5
inline constexpr int kLargePreviewWidth = 400, kLargePreviewHeight = 300;
inline constexpr int kSmallPreviewWidth = 200, kSmallPreviewHeight = 125;

// File versions ResinTinker writes, ascending; the default is 3 (ChiTuBox 1.6.3–1.8.x).
const std::vector<std::uint32_t>& versions();
inline constexpr std::uint32_t kDefaultVersion = 3;

// Resin options a version cannot store (see formats::FormatInfo::unsupportedFor).
std::map<std::string, std::string> unsupportedFor(std::uint32_t version);

struct ExportInput
{
    const SliceResult* layers = nullptr;
    ResinProfile resin;
    PrinterProfile printer;
    PrintStats stats;
    std::uint32_t version = kDefaultVersion;
};

// Encodes the whole file into `out`. Returns an error message, or nullopt on success. Stops (returning "cancelled")
// when `stop` is requested. progress->layersDone counts encoded layers.
std::optional<std::string> write(const ExportInput& in, std::vector<std::uint8_t>& out,
                                 SliceProgress* progress = nullptr, std::stop_token stop = {});

// --- reading (round-trip tests and comparison with ChiTuBox files) ---

struct LayerDef
{
    float positionZ = 0, exposure = 0, lightOff = 0;
    std::uint32_t address = 0, size = 0, pageNumber = 0, tableSize = 0;
    // Extended definition (version >= 3); speeds in mm/min as stored.
    bool extended = false;
    std::uint32_t totalSize = 0;
    float liftHeight = 0, liftSpeed = 0, lift2Height = 0, lift2Speed = 0;
    float retractSpeed = 0, retract2Height = 0, retract2Speed = 0;
    float restBeforeLift = 0, restAfterLift = 0, restAfterRetract = 0, lightPwm = 0;
};

struct Preview
{
    int width = 0, height = 0;
    std::vector<std::uint16_t> pixels; // RGB565 (CTB's RGB15 with the repeat bit cleared), row-major
};

struct File
{
    // Header (speeds in the tables below are in mm/min as stored).
    std::uint32_t magic = 0, version = 0;
    float bedX = 0, bedY = 0, bedZ = 0, totalHeight = 0, layerHeight = 0, exposure = 0, bottomExposure = 0,
          lightOff = 0;
    std::uint32_t bottomLayers = 0, resolutionX = 0, resolutionY = 0, layerCount = 0, printTime = 0, projector = 0,
                  antiAliasLevel = 0, encryptionKey = 0;
    std::uint16_t lightPwm = 0, bottomLightPwm = 0;
    // Print parameters.
    float bottomLiftHeight = 0, bottomLiftSpeed = 0, liftHeight = 0, liftSpeed = 0, retractSpeed = 0, volumeMl = 0,
          weightG = 0, cost = 0, bottomLightOff = 0, ppLightOff = 0;
    std::uint32_t ppBottomLayers = 0, ppPadding4 = 0;
    // Slicer info.
    float bottomLift2Height = 0, bottomLift2Speed = 0, lift2Height = 0, lift2Speed = 0, retract2Height = 0,
          retract2Speed = 0;
    std::string machineName;
    std::uint8_t antiAliasFlag = 0, perLayerSettings = 0;
    std::uint32_t slicerAntiAliasLevel = 0, softwareVersion = 0, transitionLayers = 0;
    // Print parameters v4.
    bool hasV4 = false;
    float bottomRetractSpeed = 0, bottomRetract2Speed = 0, bottomRetract2Height = 0;
    std::uint32_t lastLayerIndex = 0;
    std::string disclaimer;
    Preview largePreview, smallPreview;
    std::vector<LayerDef> layers;
};

std::optional<File> read(const std::vector<std::uint8_t>& data, std::string* error = nullptr);

// Decodes layer i into 8-bit pixels (7-bit value v -> v << 1 | 1, 0 stays 0), row-major in the file's orientation.
std::optional<std::vector<std::uint8_t>> decodeLayer(const File& file, const std::vector<std::uint8_t>& data,
                                                     std::size_t layer);

// 7-bit grey RLE on a full 8-bit image (exposed for tests).
std::vector<std::uint8_t> encodeRle(const std::vector<std::uint8_t>& image);
bool decodeRle(const std::uint8_t* data, std::size_t size, std::vector<std::uint8_t>& image);

// ChiTuBox's per-layer XOR keystream (symmetric; seed 0 leaves the data unchanged).
void cryptLayer(std::uint32_t seed, std::uint32_t layerIndex, std::span<std::uint8_t> data);

} // namespace resintinker::core::ctb
