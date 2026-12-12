#pragma once

// Anycubic Photon Workshop binary files (".pwma", ".pwmb", ".pm3n", ".pm5s"…, file versions 515–518, "PW0" 4-bit RLE).
// Ported from UVtools (https://github.com/sn4k3/UVtools, UVtools.Core/FileFormats/AnycubicFile.cs,
// AGPL-3.0-or-later, (c) Tiago Conceição). Field order, sizes and constants follow that implementation.
//
// Image convention (as PrusaSlicer's SLA rasters): the file image is the plate seen from above with row 0
// at the maximum Y; printer "mirror X/Y" flips it further. Sliced layers have row 0 at minimum Y.

#include "resintinker/core/printer.hpp"
#include "resintinker/core/printstats.hpp"
#include "resintinker/core/resin.hpp"
#include "resintinker/core/slicer.hpp"

#include <cstdint>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace resintinker::core::anycubic {

struct Machine
{
    std::string_view extension;
    std::string_view name;               // machine table name (UVtools' machine name)
    std::string_view printers;           // printers using the extension, for the UI
    std::vector<std::uint32_t> versions; // ascending
    std::uint32_t defaultVersion = 516;
};

// Every extension of the binary family, in UI order.
const std::vector<Machine>& machines();
// Known machine for an output format (extension without dot), or nullptr.
const Machine* machineFor(std::string_view extension);

struct Rgb565Image
{
    int width = 224;
    int height = 168;
    std::vector<std::uint16_t> pixels; // row-major, width × height
};

// Top-down preview of the sliced plate (+Y up, not mirrored): lit area tinted by the height of its top layer.
Rgb565Image makePreview(const SliceResult& result, int width = 224, int height = 168);

struct ExportInput
{
    const SliceResult* layers = nullptr;
    ResinProfile resin;
    PrinterProfile printer;
    PrintStats stats;
    Rgb565Image preview;  // 224 × 168; rendered from the layers when empty
    Rgb565Image preview2; // 330 × 190, version 518; rendered from the layers when empty
    std::uint32_t version = 516;
    std::string softwareVersion = "dev"; // software table (version >= 517)
};

// Encodes the whole file into `out`. Returns an error message, or nullopt on success. Stops (returning
// "cancelled") when `stop` is requested. progress->layersDone counts encoded layers.
std::optional<std::string> write(const ExportInput& in, std::vector<std::uint8_t>& out,
                                 SliceProgress* progress = nullptr, std::stop_token stop = {});

// --- reading (round-trip tests, later: opening files) ---

struct LayerDef
{
    std::uint32_t address = 0, length = 0;
    float liftHeight = 0, liftSpeed = 0, exposure = 0, layerHeight = 0;
    std::uint32_t nonZeroPixels = 0;
};

struct File
{
    std::uint32_t version = 0;
    std::uint32_t tables = 0;
    float pixelSizeUm = 0, layerHeight = 0, exposure = 0, lightOff = 0, bottomExposure = 0, bottomLayers = 0;
    float liftHeight = 0, liftSpeed = 0, retractSpeed = 0, volumeMl = 0;
    std::uint32_t antiAliasing = 0, resolutionX = 0, resolutionY = 0, printTime = 0, transitionLayers = 0;
    bool perLayerSettings = false;
    int previewWidth = 0, previewHeight = 0;
    std::vector<std::uint8_t> greyTable;
    // Version 516: advanced mode (two-stage lifts), extra / machine tables. Retract speed = fast (first) stage,
    // retract 2 speed = slow stage near the vat.
    bool advancedMode = false;
    float bottomLiftHeight = 0, bottomLiftSpeed = 0, bottomRetractSpeed = 0;
    float bottomLift2Height = 0, bottomLift2Speed = 0, bottomRetract2Speed = 0;
    float normalLiftHeight = 0, normalLiftSpeed = 0, normalRetractSpeed = 0;
    float normalLift2Height = 0, normalLift2Speed = 0, normalRetract2Speed = 0;
    std::string machineName, layerImageFormat;
    float displayWidth = 0, displayHeight = 0, machineZ = 0;
    std::uint32_t machineTableLength = 0, propertyFields = 0, maxFileVersion = 0, headerLength = 0;
    // Machine table, version 518.
    float pixelWidthUm = 0, pixelHeightUm = 0;
    std::uint32_t machineResolutionX = 0, machineResolutionY = 0, displayCount = 0;
    // Version 517: software and model tables.
    std::string softwareName, softwareVersion;
    bool hasModel = false;
    float modelMinX = 0, modelMinY = 0, modelMinZ = 0, modelMaxX = 0, modelMaxY = 0, modelMaxZ = 0;
    // Version 518: sub-layer definitions and the second preview.
    struct SubLayer
    {
        std::uint32_t address = 0, length = 0, nonZeroPixels = 0;
    };
    std::vector<SubLayer> subLayers;
    int preview2Width = 0, preview2Height = 0;
    std::vector<LayerDef> layers;
};

std::optional<File> read(const std::vector<std::uint8_t>& data, std::string* error = nullptr);
// Decodes layer i into 8-bit pixels (4-bit value v -> v * 17), row-major in the file's orientation.
std::optional<std::vector<std::uint8_t>> decodeLayer(const File& file, const std::vector<std::uint8_t>& data,
                                                     std::size_t layer);

// PW0 codec on a full 8-bit image (exposed for tests).
std::vector<std::uint8_t> encodePw0(const std::vector<std::uint8_t>& image);
bool decodePw0(const std::uint8_t* data, std::size_t size, std::vector<std::uint8_t>& image);

} // namespace resintinker::core::anycubic
