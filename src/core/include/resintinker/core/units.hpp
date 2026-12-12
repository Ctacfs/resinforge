#pragma once

// Display units (design: add-units). Everything is stored in millimeters and mm/s; only display and input convert.
// Qt-free.

namespace resintinker::core {

enum class LengthUnit { Millimeter = 0, Inch = 1 };
enum class SpeedUnit { MmPerSecond = 0, MmPerMinute = 1 };

struct UnitSettings
{
    LengthUnit length = LengthUnit::Millimeter;
    SpeedUnit speed = SpeedUnit::MmPerSecond;
    bool operator==(const UnitSettings&) const = default;
};

inline constexpr double kMmPerInch = 25.4;

[[nodiscard]] double lengthToDisplay(double mm, LengthUnit u);
[[nodiscard]] double lengthFromDisplay(double v, LengthUnit u);
[[nodiscard]] double speedToDisplay(double mmS, SpeedUnit u);
[[nodiscard]] double speedFromDisplay(double v, SpeedUnit u);
// Decimals and wheel/arrow step of a field given in mm (mm/s) for the display unit.
[[nodiscard]] int lengthDecimals(int mmDecimals, LengthUnit u);
[[nodiscard]] double lengthStep(double mmStep, LengthUnit u);
[[nodiscard]] int speedDecimals(int mmSDecimals, SpeedUnit u);
[[nodiscard]] double speedStep(double mmSStep, SpeedUnit u);
// Nearest of 1, 2 or 5 × 10ⁿ.
[[nodiscard]] double niceStep(double v);
// Ruler: the smallest major step (in display units) whose labels are at least minPixels apart, given the pixels per
// display unit.
[[nodiscard]] double rulerStep(double pixelsPerUnit, double minPixels, LengthUnit u);

} // namespace resintinker::core
