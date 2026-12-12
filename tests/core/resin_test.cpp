#include "resintinker/core/prusa_ini.hpp"
#include "resintinker/core/resin.hpp"

#include <algorithm>
#include <gtest/gtest.h>

using namespace resintinker::core;

namespace {
bool contains(const std::vector<std::string>& v, const std::string& s)
{
    return std::find(v.begin(), v.end(), s) != v.end();
}

// Materials from PrusaSlicer 2.9.7's vendor bundle resources/profiles/AnycubicSLA.ini (AGPL-3.0), shortened.
constexpr const char* kBundle = R"(
[printer:Anycubic Photon Mono X]
printer_technology = SLA
display_pixels_x = 3840

[sla_material:*common ANYCUBIC SLA*]
compatible_printers_condition = printer_notes=~/.*VENDOR_ANYCUBIC.*/ and printer_notes=~/.*SLA.*/
compatible_prints_condition = layer_height == 0.05
exposure_time = 7
initial_exposure_time = 40
initial_layer_height = 0.05
material_correction = 1,1,1
area_fill = 45
material_notes = #Distances are defined in mm, speeds are defined in mm/s.\n#Delay is defined in s.\nLIFT_DISTANCE=8.0\nLIFT_SPEED=2.5\nRETRACT_SPEED=3.0\nBOTTOM_LIFT_SPEED=2.0\nBOTTOM_LIFT_DISTANCE=9.0\nDELAY_BEFORE_EXPOSURE=0.5\nANTIALIASING=1

[sla_material:*common 0.05 ANYCUBIC SLA*]
inherits = *common ANYCUBIC SLA*

[sla_material:Generic Blue Resin @MONO 0.05]
inherits = *common 0.05 ANYCUBIC SLA*
exposure_time = 2.5
initial_exposure_time = 40
material_type = Tough
material_vendor = Generic
material_colour = #6080EC

[sla_material:Anycubic Plant-based UV Resin Grey 28 @MONO 0.05]
inherits = *common 0.05 ANYCUBIC SLA*
exposure_time = 2
initial_exposure_time = 28
material_type = Plant-Based
material_vendor = Anycubic
material_colour = #808080
compatible_printers = "Anycubic Photon Mono X";"Other"
material_notes = LIFT_SPEED=2
)";
} // namespace

TEST(ResinProfile, BuiltinIsValidAndBestForMono4K)
{
    const ResinProfile r = genericMono4KResin();
    EXPECT_TRUE(r.validate().empty());
    EXPECT_TRUE(r.isBestFor(photonMono4K()));
    PrinterProfile other = photonMono4K();
    other.name = "Something else";
    other.model = "PHOTON MONO 4K"; // matched by model, case-insensitively
    EXPECT_TRUE(r.isBestFor(other) == false);
    ResinProfile byModel = r;
    byModel.bestFor = {"photon mono 4k"};
    EXPECT_TRUE(byModel.isBestFor(other));
}

TEST(ResinProfile, ValidationRanges)
{
    ResinProfile r = genericMono4KResin();
    r.normalExposureS = 0;
    r.antiAliasing = 3;
    r.bottomLayers = 101;
    r.layerHeightMm = 0.5;
    std::vector<std::string> fields;
    for (const auto& e : r.validate()) {
        fields.push_back(e.field);
    }
    EXPECT_TRUE(contains(fields, "normalExposureS"));
    EXPECT_TRUE(contains(fields, "antiAliasing"));
    EXPECT_TRUE(contains(fields, "bottomLayers"));
    EXPECT_TRUE(contains(fields, "layerHeightMm"));
    EXPECT_EQ(fields.size(), 4u);
}

TEST(ResinProfile, FieldTableCoversEveryNumber)
{
    ResinProfile r;
    double v = 1.0;
    for (const auto& f : resinNumberFields()) {
        f.set(r, f.integer ? 1 : (v += 0.125));
        EXPECT_DOUBLE_EQ(f.get(r), f.integer ? 1 : v) << f.key;
    }
    EXPECT_EQ(resinNumberFields().size(), 24u);
    EXPECT_NE(findResinNumberField("retractSpeedMmS"), nullptr);
    EXPECT_EQ(findResinNumberField("nope"), nullptr);
}

TEST(PrusaIniResin, ImportsAnycubicBundleWithNotes)
{
    const ResinImport r = importPrusaResins(kBundle, "AnycubicSLA");
    ASSERT_TRUE(r.error.empty()) << r.error;
    ASSERT_EQ(r.resins.size(), 2u) << "abstract sections skipped";
    const ResinProfile& blue = r.resins[0].profile;
    EXPECT_EQ(blue.name, "Generic Blue Resin @MONO 0.05");
    EXPECT_DOUBLE_EQ(blue.normalExposureS, 2.5);
    EXPECT_DOUBLE_EQ(blue.bottomExposureS, 40);
    EXPECT_DOUBLE_EQ(blue.layerHeightMm, 0.05);
    EXPECT_DOUBLE_EQ(blue.normalLiftHeightMm, 8.0) << "from inherited notes";
    EXPECT_DOUBLE_EQ(blue.normalLiftSpeedMmS, 2.5);
    EXPECT_DOUBLE_EQ(blue.retractSpeedMmS, 3.0);
    EXPECT_DOUBLE_EQ(blue.bottomLiftHeightMm, 9.0);
    EXPECT_DOUBLE_EQ(blue.bottomLiftSpeedMmS, 2.0);
    EXPECT_DOUBLE_EQ(blue.normalLightOffS, 0.5);
    EXPECT_EQ(blue.antiAliasing, 1);
    EXPECT_EQ(blue.vendor, "Generic");
    EXPECT_EQ(blue.colour, "#6080EC");
    EXPECT_EQ(blue.notes,
              "#Distances are defined in mm, speeds are defined in mm/s.\n#Delay is defined in s.");
    EXPECT_TRUE(contains(r.resins[0].defaulted, "bottomLayers"));
    EXPECT_FALSE(contains(r.resins[0].defaulted, "normalExposureS"));
    EXPECT_TRUE(contains(r.resins[0].ignoredKeys, "compatible_printers_condition"));

    const ResinProfile& grey = r.resins[1].profile;
    EXPECT_DOUBLE_EQ(grey.normalLiftSpeedMmS, 2.0) << "own notes override inherited ones";
    EXPECT_EQ(grey.bestFor, (std::vector<std::string>{"Anycubic Photon Mono X", "Other"}));
}

TEST(PrusaIniResin, RejectsFilesWithoutMaterials)
{
    EXPECT_FALSE(importPrusaResins("printer_technology = SLA\ndisplay_pixels_x = 1\n", "f").error.empty());
}

TEST(PrusaIniResin, RoundTrip)
{
    ResinProfile p = genericMono4KResin();
    p.name = "My grey";
    p.notes = "line 1\nline 2";
    p.bestFor = {"Anycubic Photon Mono 4K", "My \"Mono\""};
    p.bottomLayers = 4;
    p.bottomLightOffS = 2.5;
    p.transitionLayers = 3;
    p.antiAliasing = 8;
    p.normalExposureS = 2.2;
    p.xyCompensationMm = -0.04;
    p.elephantFootMm = 0.15;
    const std::string ini = exportPrusaResin(p);
    EXPECT_EQ(ini.find("compatible_printers"), std::string::npos);
    const ResinImport r = importPrusaResins(ini, "x");
    ASSERT_EQ(r.resins.size(), 1u) << r.error;
    ResinProfile expected = p;
    expected.bestFor = {"Anycubic Photon Mono 4K", "My Mono"}; // quotes cannot travel in INI lists
    EXPECT_EQ(r.resins[0].profile, expected);
    EXPECT_TRUE(r.resins[0].defaulted.empty());
}

TEST(PrusaIniResin, ReadsResinForgeExtensionLines)
{
    ResinProfile p = genericMono4KResin();
    p.name = "Old grey";
    p.bestFor = {"Anycubic Photon Mono 4K"};
    p.xyCompensationMm = -0.03;
    std::string ini = exportPrusaResin(p);
    for (std::size_t pos = 0; (pos = ini.find("; resintinker.", pos)) != std::string::npos; pos += 13) {
        ini.replace(pos, 14, "; resinforge.");
    }
    ASSERT_EQ(ini.find("resintinker."), std::string::npos);
    const ResinImport r = importPrusaResins(ini, "x");
    ASSERT_EQ(r.resins.size(), 1u) << r.error;
    EXPECT_EQ(r.resins[0].profile, p);
}
