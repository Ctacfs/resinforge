#include "resintinker/core/units.hpp"

#include <gtest/gtest.h>

using namespace resintinker::core;

TEST(Units, Conversions)
{
    EXPECT_DOUBLE_EQ(lengthToDisplay(25.4, LengthUnit::Inch), 1.0);
    EXPECT_DOUBLE_EQ(lengthFromDisplay(2.0, LengthUnit::Inch), 50.8);
    EXPECT_DOUBLE_EQ(lengthToDisplay(7.5, LengthUnit::Millimeter), 7.5);
    // Spec example: 2 mm/s shows as 120 mm/min, typing 90 stores 1.5 mm/s.
    EXPECT_DOUBLE_EQ(speedToDisplay(2.0, SpeedUnit::MmPerMinute), 120.0);
    EXPECT_DOUBLE_EQ(speedFromDisplay(90.0, SpeedUnit::MmPerMinute), 1.5);
    EXPECT_DOUBLE_EQ(speedFromDisplay(1.25, SpeedUnit::MmPerSecond), 1.25);
}

TEST(Units, DecimalsAndSteps)
{
    EXPECT_EQ(lengthDecimals(2, LengthUnit::Inch), 3);
    EXPECT_EQ(lengthDecimals(3, LengthUnit::Inch), 4);
    EXPECT_EQ(lengthDecimals(1, LengthUnit::Millimeter), 1);
    EXPECT_DOUBLE_EQ(lengthStep(1.0, LengthUnit::Inch), 0.05);
    EXPECT_DOUBLE_EQ(lengthStep(0.1, LengthUnit::Inch), 0.005);
    EXPECT_DOUBLE_EQ(lengthStep(0.5, LengthUnit::Millimeter), 0.5);
    EXPECT_EQ(speedDecimals(1, SpeedUnit::MmPerMinute), 0);
    EXPECT_DOUBLE_EQ(speedStep(0.1, SpeedUnit::MmPerMinute), 6.0);
    EXPECT_DOUBLE_EQ(niceStep(0.0394), 0.05);
    EXPECT_DOUBLE_EQ(niceStep(0.0039), 0.005);
    EXPECT_DOUBLE_EQ(niceStep(1.2), 1.0);
    EXPECT_DOUBLE_EQ(niceStep(2.5), 2.0);
}

TEST(Units, RulerSteps)
{
    // 50 px minimum: 10 px per mm -> 5 mm; 254 px per inch -> 0.5 in.
    EXPECT_DOUBLE_EQ(rulerStep(10, 50, LengthUnit::Millimeter), 5);
    EXPECT_DOUBLE_EQ(rulerStep(254, 50, LengthUnit::Inch), 0.5);
    EXPECT_DOUBLE_EQ(rulerStep(10000, 50, LengthUnit::Inch), 0.01);
    EXPECT_DOUBLE_EQ(rulerStep(1, 50, LengthUnit::Inch), 5);
}
