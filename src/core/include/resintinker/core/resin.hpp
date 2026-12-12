#pragma once

// Resin profile: the print parameters that depend on the resin (and layer height). Qt-free; persisted by
// settings/ProfileStore, exchanged with PrusaSlicer by prusa_ini.hpp. Speeds in mm/s, times in seconds.

#include "resintinker/core/printer.hpp"

#include <functional>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace resintinker::core {

struct ResinProfile
{
    std::string name;
    std::string vendor;
    std::string materialType;
    std::string colour; // "#RRGGBB" or empty
    std::string notes;
    std::vector<std::string> bestFor; // printer names (or models)

    double layerHeightMm = 0.05;
    int antiAliasing = 4; // 1, 2, 4 or 8
    int bottomLayers = 6;
    int transitionLayers = 0;
    double bottomExposureS = 35;
    double bottomLightOffS = 1.0;
    // Two-stage motion per group: lift height/speed (slow), then lift height 2/speed 2 (fast; height 0 = one stage);
    // back down: the rest of the total lift at the retract speed, then retract height 2 at retract speed 2.
    double bottomLiftHeightMm = 8;
    double bottomLiftSpeedMmS = 1;
    double bottomLift2HeightMm = 0;
    double bottomLift2SpeedMmS = 4;
    double bottomRetractSpeedMmS = 3;
    double bottomRetract2HeightMm = 8;
    double bottomRetract2SpeedMmS = 3;
    double normalExposureS = 2.5;
    double normalLightOffS = 0.5;
    double normalLiftHeightMm = 6;
    double normalLiftSpeedMmS = 2;
    double normalLift2HeightMm = 0;
    double normalLift2SpeedMmS = 4;
    double retractSpeedMmS = 3; // normal layers
    double normalRetract2HeightMm = 6;
    double retract2SpeedMmS = 3;
    double xyCompensationMm = 0; // every layer grows (+) or shrinks (−) by this distance
    double elephantFootMm = 0;   // bottom layers shrink by this distance in addition

    std::map<std::string, std::string> extra; // unknown keys from newer files, written back unchanged

    [[nodiscard]] std::vector<FieldError> validate() const;
    // Is the printer in "best for" (by profile name or model, case-insensitive)?
    [[nodiscard]] bool isBestFor(const PrinterProfile& printer) const;

    bool operator==(const ResinProfile&) const = default;
};

// Numeric fields, in display order: the single source for validation, JSON keys and UI ranges.
struct ResinNumberField
{
    const char* key;
    double min;
    double max;
    bool integer;
    double (*get)(const ResinProfile&);
    void (*set)(ResinProfile&, double);
};
// The usual replacement for an unsupported option (pre-fills the printer manager; nullptr: none). What a printer
// actually uses is in its profile (PrinterProfile::unsupportedResinFields).
const char* suggestedResinReplacement(std::string_view key);
// A file without some two-stage values means one stage, the movement of before: retract speeds of the missing
// stages = the retract speed, retract heights 2 = the first lift heights (lift heights 2 keep their default 0).
void defaultMissingTwoStage(ResinProfile& p, const std::function<bool(std::string_view key)>& present);
std::span<const ResinNumberField> resinNumberFields();
const ResinNumberField* findResinNumberField(std::string_view key);

// Built-in "Generic Standard Resin @ Mono 4K 0.05" (conservative values); also the defaults for imports.
ResinProfile genericMono4KResin();

} // namespace resintinker::core
