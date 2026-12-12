#include "mesh_generators.hpp"
#include "test_env.hpp"
#include "resintinker/core/formats/anycubic.hpp"
#include "resintinker/core/formats/registry.hpp"
#include "resintinker/core/printstats.hpp"
#include "resintinker/core/slicer.hpp"

#include <set>
#include <stdexcept>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <gtest/gtest.h>

using namespace resintinker;
namespace ac = core::anycubic;

namespace {

struct Sliced
{
    core::SliceResult result;
    core::ResinProfile resin;
    core::PrinterProfile printer;
    core::PrintStats stats;
};

// An asymmetric part (sphere with a handle towards +X) so mirroring errors are visible.
Sliced sliceHandle(double layer = 0.1, int aa = 4, const core::PrinterProfile& printer = core::photonMono4K())
{
    Sliced s;
    s.printer = printer;
    s.resin = core::genericMono4KResin();
    s.resin.layerHeightMm = layer;
    s.resin.antiAliasing = aa;
    core::SliceInput in = core::SliceInput::forPrinter(s.printer, layer, aa);
    in.objects.push_back({std::make_shared<const core::Mesh>(test::makeSphereWithHandle(20000, 10.0f)),
                          core::Mat3d::identity(),
                          {20, 10, 10}});
    s.result = *core::slice(in);
    std::vector<double> areas;
    for (std::size_t i = 0; i < s.result.layers.size(); ++i) {
        areas.push_back(s.result.layerAreaMm2(i));
    }
    s.stats = core::computeStats(s.resin, areas, layer);
    return s;
}

ac::ExportInput exportOf(const Sliced& s, std::uint32_t version = 516)
{
    ac::ExportInput in;
    in.layers = &s.result;
    in.resin = s.resin;
    in.printer = s.printer;
    in.stats = s.stats;
    in.preview = ac::makePreview(s.result);
    in.version = version;
    return in;
}

} // namespace

TEST(Pw0, LongRunsAndGreyLevels)
{
    std::vector<std::uint8_t> img(3840 * 3, 0);
    for (int x = 100; x < 5000; ++x) {
        img[std::size_t(x)] = 255;
    }
    img[6000] = 128; // grey 8
    img[6001] = 20;  // grey 1
    img[6002] = 10;  // below one level: dark
    const auto enc = ac::encodePw0(img);
    std::vector<std::uint8_t> back(img.size());
    ASSERT_TRUE(ac::decodePw0(enc.data(), enc.size(), back));
    EXPECT_EQ(back[99], 0);
    EXPECT_EQ(back[100], 255);
    EXPECT_EQ(back[4999], 255); // a 4900-pixel white run is split at 4095
    EXPECT_EQ(back[5000], 0);
    EXPECT_EQ(back[6000], 0x88);
    EXPECT_EQ(back[6001], 0x11);
    EXPECT_EQ(back[6002], 0);
    // 2-byte runs for 0/15: first byte of a long dark run starts with nibble 0.
    EXPECT_EQ(enc[0] >> 4, 0);
}

TEST(Anycubic, MachineTable)
{
    const auto* m = ac::machineFor("pwma");
    ASSERT_NE(m, nullptr);
    EXPECT_EQ(m->name, "Photon Mono 4K");
    EXPECT_EQ(m->versions.back(), 516u);
    EXPECT_EQ(m->defaultVersion, 516u);
    EXPECT_EQ(ac::machines().size(), 18u);
    for (const auto& mm : ac::machines()) {
        EXPECT_NE(std::find(mm.versions.begin(), mm.versions.end(), mm.defaultVersion), mm.versions.end())
            << mm.extension;
    }
    ASSERT_NE(ac::machineFor("pwmb"), nullptr);
    EXPECT_EQ(ac::machineFor("pwmb")->name, "Photon Mono X 6K / M3 Plus");
    EXPECT_EQ(ac::machineFor("pm5s")->defaultVersion, 518u);
    EXPECT_EQ(ac::machineFor("ctb"), nullptr);
    EXPECT_EQ(core::photonMono4K().outputFormat, "pwma");
}

TEST(Anycubic, RoundTrip516)
{
    const Sliced s = sliceHandle();
    std::vector<std::uint8_t> file;
    ASSERT_FALSE(ac::write(exportOf(s), file));
    std::string err;
    const auto f = ac::read(file, &err);
    ASSERT_TRUE(f) << err;
    EXPECT_EQ(f->version, 516u);
    EXPECT_EQ(f->tables, 8u);
    EXPECT_EQ(f->resolutionX, 3840u);
    EXPECT_EQ(f->resolutionY, 2400u);
    EXPECT_NEAR(f->pixelSizeUm, 35.0, 1e-3);
    EXPECT_NEAR(f->layerHeight, 0.1, 1e-6);
    EXPECT_NEAR(f->exposure, s.resin.normalExposureS, 1e-6);
    EXPECT_NEAR(f->bottomExposure, s.resin.bottomExposureS, 1e-6);
    EXPECT_NEAR(f->bottomLayers, s.resin.bottomLayers, 1e-6);
    EXPECT_NEAR(f->liftHeight, s.resin.normalLiftHeightMm, 1e-6);
    EXPECT_NEAR(f->retractSpeed, s.resin.retractSpeedMmS, 1e-6);
    EXPECT_NEAR(f->volumeMl, s.stats.volumeMl, 1e-4);
    EXPECT_EQ(f->antiAliasing, 4u);
    EXPECT_EQ(f->printTime, std::uint32_t(std::lround(s.stats.printSeconds)));
    EXPECT_EQ(f->previewWidth, 224);
    EXPECT_EQ(f->previewHeight, 168);
    ASSERT_EQ(f->greyTable.size(), 16u);
    EXPECT_EQ(f->greyTable[0], 63);
    EXPECT_EQ(f->greyTable[3], 255);
    EXPECT_EQ(f->machineName, "Photon Mono 4K");
    EXPECT_EQ(f->layerImageFormat, "pw0Img");
    EXPECT_NEAR(f->displayWidth, 134.4, 1e-4);
    EXPECT_NEAR(f->machineZ, 165.0, 1e-4);
    EXPECT_NEAR(f->bottomLiftHeight, s.resin.bottomLiftHeightMm, 1e-6);
    EXPECT_NEAR(f->normalLiftSpeed, s.resin.normalLiftSpeedMmS, 1e-6);
    ASSERT_EQ(f->layers.size(), s.result.layers.size());
    EXPECT_NEAR(f->layers[0].exposure, s.resin.bottomExposureS, 1e-6);
    EXPECT_NEAR(f->layers[0].liftHeight, s.resin.bottomLiftHeightMm, 1e-6);
    EXPECT_NEAR(f->layers.back().exposure, s.resin.normalExposureS, 1e-6);

    // Every layer decodes to the sliced layer (rows flipped: file row 0 = max Y; built-in mirror X),
    // quantized to 16 levels.
    const int w = s.result.width, h = s.result.height;
    std::vector<std::uint8_t> src(std::size_t(w) * std::size_t(h));
    for (std::size_t i = 0; i < f->layers.size(); i += 17) {
        const auto img = ac::decodeLayer(*f, file, i);
        ASSERT_TRUE(img);
        s.result.layers[i].decode(src);
        std::size_t mismatches = 0;
        for (int y = 0; y < h; y += 3) {
            for (int x = 0; x < w; x += 3) {
                const int sx = s.printer.mirrorX ? w - 1 - x : x;
                const std::uint8_t expected =
                    std::uint8_t(((src[std::size_t(h - 1 - y) * w + sx] >> 4) * 17));
                mismatches += (*img)[std::size_t(y) * w + x] != expected;
            }
        }
        EXPECT_EQ(mismatches, 0u) << "layer " << i;
        std::uint32_t nonZero = 0;
        for (const auto& r : s.result.layers[i].runs()) {
            nonZero += r.value >= 16 ? r.length : 0; // lit after the 16-level quantization
        }
        EXPECT_EQ(f->layers[i].nonZeroPixels, nonZero);
    }
}

TEST(Anycubic, HandleEndsUpOnTheMirroredSide)
{
    // The handle points to +X; the Mono 4K mirrors X, so in the file it is at the left (low columns).
    const Sliced s = sliceHandle(0.5, 1);
    std::vector<std::uint8_t> file;
    ASSERT_FALSE(ac::write(exportOf(s), file));
    const auto f = ac::read(file);
    ASSERT_TRUE(f);
    const std::size_t mid = f->layers.size() / 2;
    const auto img = *ac::decodeLayer(*f, file, mid);
    // Model center at X = +20 mm → source column 1920 + 571; mirrored → 1920 - 571 - 1.
    long sumX = 0, count = 0;
    for (int y = 0; y < 2400; ++y) {
        for (int x = 0; x < 3840; ++x) {
            if (img[std::size_t(y) * 3840 + x]) {
                sumX += x;
                ++count;
            }
        }
    }
    ASSERT_GT(count, 0);
    EXPECT_LT(static_cast<double>(sumX) / static_cast<double>(count), 1920 - 400);
}

TEST(Anycubic, TwoStageLift)
{
    Sliced s = sliceHandle(0.5, 2);
    // Spec example: normal layers lift 2 mm at 1 mm/s, then 4 mm at 4 mm/s.
    s.resin.normalLiftHeightMm = 2;
    s.resin.normalLiftSpeedMmS = 1;
    s.resin.normalLift2HeightMm = 4;
    s.resin.normalLift2SpeedMmS = 4;
    s.resin.retractSpeedMmS = 5;
    s.resin.retract2SpeedMmS = 2;
    s.resin.bottomRetractSpeedMmS = 3.5;
    s.resin.bottomRetract2SpeedMmS = 0.5;
    std::vector<std::uint8_t> file;
    ASSERT_FALSE(ac::write(exportOf(s), file));
    const auto f = ac::read(file);
    ASSERT_TRUE(f);
    EXPECT_TRUE(f->advancedMode);
    EXPECT_NEAR(f->liftHeight, 6.0, 1e-6); // total in the header
    EXPECT_NEAR(f->liftSpeed, 1.0, 1e-6);
    EXPECT_NEAR(f->retractSpeed, 5.0, 1e-6);
    EXPECT_NEAR(f->layers.back().liftHeight, 6.0, 1e-6);
    EXPECT_NEAR(f->layers.front().liftHeight, s.resin.bottomLiftHeightMm, 1e-6); // bottom: one stage
    EXPECT_NEAR(f->normalLiftHeight, 2.0, 1e-6);
    EXPECT_NEAR(f->normalLiftSpeed, 1.0, 1e-6);
    EXPECT_NEAR(f->normalLift2Height, 4.0, 1e-6);
    EXPECT_NEAR(f->normalLift2Speed, 4.0, 1e-6);
    EXPECT_NEAR(f->normalRetractSpeed, 5.0, 1e-6);
    EXPECT_NEAR(f->normalRetract2Speed, 2.0, 1e-6);
    EXPECT_NEAR(f->bottomLift2Height, 0.0, 1e-6);
    EXPECT_NEAR(f->bottomRetractSpeed, 3.5, 1e-6);
    EXPECT_NEAR(f->bottomRetract2Speed, 0.5, 1e-6);

    // One stage: advanced mode off. 515 (no EXTRA table): total height at the first-stage speed.
    std::vector<std::uint8_t> v515;
    ASSERT_FALSE(ac::write(exportOf(s, 515), v515));
    const auto g = ac::read(v515);
    ASSERT_TRUE(g);
    EXPECT_NEAR(g->liftHeight, 6.0, 1e-6);
    EXPECT_NEAR(g->liftSpeed, 1.0, 1e-6);
    const Sliced one = sliceHandle(0.5, 2);
    ASSERT_FALSE(ac::write(exportOf(one), file));
    EXPECT_FALSE(ac::read(file)->advancedMode);
}

TEST(Anycubic, Version515HasNoExtraTables)
{
    const Sliced s = sliceHandle(0.5, 2);
    std::vector<std::uint8_t> file;
    ASSERT_FALSE(ac::write(exportOf(s, 515), file));
    const auto f = ac::read(file);
    ASSERT_TRUE(f);
    EXPECT_EQ(f->version, 515u);
    EXPECT_EQ(f->tables, 5u);
    EXPECT_TRUE(f->machineName.empty());
    // File mark: 12 + 9 × 4 bytes for 515, header right after.
    EXPECT_EQ(file[48], 'H');
    std::vector<std::uint8_t> f516;
    ASSERT_FALSE(ac::write(exportOf(s, 516), f516));
    EXPECT_EQ(f516[52], 'H');
}

TEST(Anycubic, UnsupportedFormatAndCancel)
{
    Sliced s = sliceHandle(0.5, 1);
    s.printer.outputFormat = "ctb";
    std::vector<std::uint8_t> file;
    const auto err = ac::write(exportOf(s), file);
    ASSERT_TRUE(err);
    EXPECT_NE(err->find("ctb"), std::string::npos);
    s.printer.outputFormat = "pwma";
    const auto badVersion = ac::write(exportOf(s, 518), file);
    ASSERT_TRUE(badVersion);
    EXPECT_NE(badVersion->find("518"), std::string::npos);
    s.printer.outputFormat = "pwma";
    std::stop_source stop;
    stop.request_stop();
    EXPECT_EQ(ac::write(exportOf(s), file, nullptr, stop.get_token()).value_or(""), "cancelled");
}

// Budget (reference machine): export 1000 Mono 4K layers <= 3 s.
TEST(AnycubicPerf, ThousandLayers)
{
    core::SliceInput in = core::SliceInput::forPrinter(core::photonMono4K(), 0.05, 4);
    in.objects.push_back({std::make_shared<const core::Mesh>(test::makeSphere(1000000, 25.0f)),
                          core::Mat3d::identity(),
                          {0, 0, 25}});
    const core::SliceResult r = *core::slice(in);
    Sliced s;
    s.result = r;
    s.printer = core::photonMono4K();
    s.resin = core::genericMono4KResin();
    const auto t0 = std::chrono::steady_clock::now();
    ac::ExportInput e = exportOf(s);
    std::vector<std::uint8_t> file;
    ASSERT_FALSE(ac::write(e, file));
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("[ perf ] pwma export: %zu layers in %.2f s (incl. preview), %.1f MB\n", r.layers.size(), sec,
                double(file.size()) / 1e6);
    if (!test::onCi()) {
        EXPECT_LE(sec, 3.0);
    }
}

namespace {
const core::PrinterProfile& builtinFor(std::string_view format)
{
    for (const auto& b : core::builtinPrinters()) {
        if (b.profile.outputFormat == format) {
            return b.profile;
        }
    }
    throw std::runtime_error("no built-in printer");
}
} // namespace

// Every format of the family at every version: read back header, machine table and a layer.
TEST(Anycubic, EveryFormatAndVersionRoundTrips)
{
    for (const auto& m : ac::machines()) {
        const Sliced s = sliceHandle(0.5, 4, builtinFor(m.extension));
        for (const std::uint32_t v : m.versions) {
            SCOPED_TRACE(std::string(m.extension) + " v" + std::to_string(v));
            std::vector<std::uint8_t> file;
            ASSERT_FALSE(ac::write(exportOf(s, v), file));
            std::string err;
            const auto f = ac::read(file, &err);
            ASSERT_TRUE(f) << err;
            EXPECT_EQ(f->version, v);
            EXPECT_EQ(f->tables, v == 518 ? 11u : v == 517 ? 9u : v == 516 ? 8u : 5u);
            EXPECT_EQ(f->headerLength, v == 518 ? 96u : v == 517 ? 92u : v == 516 ? 84u : 80u);
            EXPECT_EQ(int(f->resolutionX), s.printer.resolutionX);
            EXPECT_EQ(int(f->resolutionY), s.printer.resolutionY);
            EXPECT_EQ(f->layers.size(), s.result.layers.size());
            if (v >= 516) {
                EXPECT_EQ(f->machineName, m.name);
                EXPECT_EQ(f->machineTableLength, v == 518 ? 224u : 156u);
                EXPECT_EQ(f->propertyFields, v == 518 ? 15u : v == 517 ? 7u : 1u);
                EXPECT_EQ(f->maxFileVersion, m.versions.back());
                EXPECT_FLOAT_EQ(f->displayWidth, float(s.printer.screenWidthMm));
                EXPECT_FLOAT_EQ(f->machineZ, float(s.printer.buildHeightMm));
            }
            EXPECT_EQ(f->hasModel, v >= 517);
            EXPECT_EQ(f->softwareName, v >= 517 ? "ResinTinker" : "");
            const std::size_t mid = f->layers.size() / 2;
            const auto img = ac::decodeLayer(*f, file, mid);
            ASSERT_TRUE(img);
            std::uint32_t lit = 0;
            for (const std::uint8_t px : *img) {
                lit += px != 0;
            }
            EXPECT_EQ(lit, f->layers[mid].nonZeroPixels); // counted after the 16-level quantization, as UVtools
            EXPECT_GT(lit, 0u);
        }
    }
}

TEST(Anycubic, Version517ModelBounds)
{
    const Sliced s = sliceHandle(0.1, 4, builtinFor("pm3n"));
    std::vector<std::uint8_t> file;
    ASSERT_FALSE(ac::write(exportOf(s, 517), file));
    const auto f = ac::read(file);
    ASSERT_TRUE(f);
    ASSERT_TRUE(f->hasModel);
    // The part: sphere r = 10 mm at (20, 10) with a handle towards +X; mirror X puts it at negative X in the file,
    // the row flip puts +Y at the top (negative model Y). Bounds are centered on the plate.
    EXPECT_LT(f->modelMinX, f->modelMaxX);
    EXPECT_LT(f->modelMinY, f->modelMaxY);
    EXPECT_NEAR(f->modelMaxX, -10.0f, 0.1f); // the sphere's edge at x = +10 mirrored
    EXPECT_LT(f->modelMinX, -30.0f);          // sphere edge at +30 and the handle beyond it
    EXPECT_NEAR(f->modelMaxY - f->modelMinY, 20.0f, 0.5f);
    EXPECT_NEAR(f->modelMinY, -20.0f, 0.5f);
    EXPECT_FLOAT_EQ(f->modelMinZ, 0.0f);
    EXPECT_NEAR(f->modelMaxZ, float(s.result.layers.size()) * 0.1f, 1e-3f);
}

TEST(Anycubic, Version518SubLayersAndSecondPreview)
{
    const Sliced s = sliceHandle(0.1, 4, builtinFor("pm5s"));
    std::vector<std::uint8_t> file;
    ASSERT_FALSE(ac::write(exportOf(s, 518), file));
    const auto f = ac::read(file);
    ASSERT_TRUE(f);
    ASSERT_EQ(f->subLayers.size(), f->layers.size());
    for (std::size_t i = 0; i < f->layers.size(); ++i) {
        EXPECT_EQ(f->subLayers[i].address, f->layers[i].address);
        EXPECT_EQ(f->subLayers[i].length, f->layers[i].length);
        EXPECT_EQ(f->subLayers[i].nonZeroPixels, f->layers[i].nonZeroPixels);
    }
    EXPECT_EQ(f->preview2Width, 330);
    EXPECT_EQ(f->preview2Height, 190);
    EXPECT_EQ(f->previewWidth, 224);
    EXPECT_EQ(f->machineResolutionX, 11520u);
    EXPECT_EQ(f->machineResolutionY, 5120u);
    EXPECT_NEAR(f->pixelWidthUm, 19.0f, 0.01f);
    EXPECT_EQ(f->displayCount, 1u);
}

TEST(FormatRegistry, LookupAndVersions)
{
    namespace fm = core::formats;
    EXPECT_EQ(fm::outputFormats().size(), 19u); // 18 Anycubic + CTB
    const fm::FormatInfo* f = fm::findFormat(".PWMB");
    ASSERT_NE(f, nullptr);
    EXPECT_EQ(f->id, "pwmb");
    EXPECT_EQ(f->printers, "Photon Mono X 6K / Photon M3 Plus");
    EXPECT_TRUE(f->experimental);
    EXPECT_FALSE(fm::findFormat("pwma")->experimental);
    EXPECT_EQ(fm::findFormat("goo"), nullptr);
    core::PrinterProfile p = core::photonMono4K();
    p.outputFormat = "pwmb";
    EXPECT_EQ(fm::versionFor(*f, p), 516u);
    p.formatVersion = 517;
    EXPECT_EQ(fm::versionFor(*f, p), 517u);
    EXPECT_TRUE(p.validate().empty());
    p.outputFormat = "pwma";
    p.formatVersion = 518;
    const auto errors = p.validate();
    ASSERT_EQ(errors.size(), 1u);
    EXPECT_EQ(errors[0].field, "formatVersion");
    EXPECT_NE(errors[0].message.find("515, 516"), std::string::npos);
    p.outputFormat = "goo"; // not registered: kept, export refuses it
    EXPECT_TRUE(p.validate().empty());
    EXPECT_EQ(core::knownOutputFormats().size(), 19u);
}

TEST(BuiltinPrinters, AnycubicFamily)
{
    const auto& list = core::builtinPrinters();
    ASSERT_EQ(list.size(), 20u); // Anycubic family + Elegoo Mars 2 Pro
    EXPECT_EQ(list[0].id, "builtin:anycubic-photon-mono-4k");
    EXPECT_FALSE(list[0].experimental);
    std::set<std::string> ids;
    for (const auto& b : list) {
        ids.insert(b.id);
        EXPECT_TRUE(b.profile.validate().empty()) << b.id;
        EXPECT_NE(core::formats::findFormat(b.profile.outputFormat), nullptr) << b.id;
        EXPECT_TRUE(b.profile.mirrorX);
        EXPECT_EQ(b.experimental, b.id != list[0].id);
    }
    EXPECT_EQ(ids.size(), list.size());
    const auto* m5s = &list[0];
    for (const auto& b : list) {
        if (b.id == "builtin:anycubic-photon-mono-m5s") {
            m5s = &b;
        }
    }
    EXPECT_EQ(m5s->profile.resolutionX, 11520);
    EXPECT_DOUBLE_EQ(m5s->profile.screenWidthMm, 218.88);
    EXPECT_EQ(m5s->profile.outputFormat, "pm5s");
}

// Budget (reference machine): export 1000 Photon Mono M5s layers (11520 × 5120, version 518) <= 12 s.
TEST(AnycubicPerf, ThousandM5sLayers)
{
    const core::PrinterProfile& printer = builtinFor("pm5s");
    core::SliceInput in = core::SliceInput::forPrinter(printer, 0.05, 4);
    in.objects.push_back({std::make_shared<const core::Mesh>(test::makeSphere(1000000, 25.0f)),
                          core::Mat3d::identity(),
                          {0, 0, 25}});
    const core::SliceResult r = *core::slice(in);
    Sliced s;
    s.result = r;
    s.printer = printer;
    s.resin = core::genericMono4KResin();
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<std::uint8_t> file;
    ASSERT_FALSE(ac::write(exportOf(s, 518), file));
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("[ perf ] pm5s export: %zu layers in %.2f s (incl. previews), %.1f MB\n", r.layers.size(), sec,
                double(file.size()) / 1e6);
    if (!test::onCi()) {
        EXPECT_LE(sec, 12.0);
    }
}

// Writes one file per format and version to <temp>/resintinker-formats for checks in UVtools; run with
// --gtest_also_run_disabled_tests --gtest_filter=Anycubic.DISABLED_DumpFiles.
TEST(Anycubic, DISABLED_DumpFiles)
{
    const auto dir = std::filesystem::temp_directory_path() / "resintinker-formats";
    std::filesystem::create_directories(dir);
    for (const auto& m : ac::machines()) {
        Sliced s = sliceHandle(0.05, 4, builtinFor(m.extension));
        s.resin.normalLift2HeightMm = 4;
        s.resin.normalLift2SpeedMmS = 4;
        for (const std::uint32_t v : m.versions) {
            std::vector<std::uint8_t> file;
            ASSERT_FALSE(ac::write(exportOf(s, v), file));
            const auto path = dir / ("handle-v" + std::to_string(v) + "." + std::string(m.extension));
            std::ofstream f(path, std::ios::binary);
            ASSERT_TRUE(f);
            f.write(reinterpret_cast<const char*>(file.data()), std::streamsize(file.size()));
        }
    }
    std::printf("written to %s\n", dir.string().c_str());
}
