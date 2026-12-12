#include "resintinker/core/units.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace resintinker::core {

double lengthToDisplay(double mm, LengthUnit u)
{
    return u == LengthUnit::Inch ? mm / kMmPerInch : mm;
}

double lengthFromDisplay(double v, LengthUnit u)
{
    return u == LengthUnit::Inch ? v * kMmPerInch : v;
}

double speedToDisplay(double mmS, SpeedUnit u)
{
    return u == SpeedUnit::MmPerMinute ? mmS * 60.0 : mmS;
}

double speedFromDisplay(double v, SpeedUnit u)
{
    return u == SpeedUnit::MmPerMinute ? v / 60.0 : v;
}

int lengthDecimals(int mmDecimals, LengthUnit u)
{
    return u == LengthUnit::Inch ? std::max(mmDecimals + 1, 3) : mmDecimals;
}

double niceStep(double v)
{
    if (!(v > 0) || !std::isfinite(v)) {
        return 1;
    }
    const double p = std::pow(10.0, std::floor(std::log10(v)));
    const double m = v / p;
    const double n = m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10;
    return n * p;
}

double lengthStep(double mmStep, LengthUnit u)
{
    return u == LengthUnit::Inch ? niceStep(mmStep / kMmPerInch) : mmStep;
}

int speedDecimals(int mmSDecimals, SpeedUnit u)
{
    return u == SpeedUnit::MmPerMinute ? std::max(0, mmSDecimals - 1) : mmSDecimals;
}

double speedStep(double mmSStep, SpeedUnit u)
{
    return u == SpeedUnit::MmPerMinute ? mmSStep * 60.0 : mmSStep;
}

double rulerStep(double pixelsPerUnit, double minPixels, LengthUnit u)
{
    static constexpr double kMm[] = {0.1, 0.5, 1, 5, 10, 50, 100};
    static constexpr double kIn[] = {0.01, 0.05, 0.1, 0.5, 1, 2, 5};
    const auto& steps = u == LengthUnit::Inch ? kIn : kMm;
    for (const double s : steps) {
        if (s * pixelsPerUnit >= minPixels) {
            return s;
        }
    }
    return steps[std::size(steps) - 1];
}

} // namespace resintinker::core
