#include "mesh_generators.hpp"
#include "resinforge/core/formats/anycubic.hpp"
#include "resinforge/core/printstats.hpp"
#include "resinforge/core/slicer.hpp"

#include <chrono>
#include <cstdio>
#include <gtest/gtest.h>

using namespace resinforge;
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
Sliced sliceHandle(double layer = 0.1, int aa = 4)
{
    Sliced s;
    s.printer = core::photonMono4K();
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
    EXPECT_EQ(ac::machineFor("pwmb"), nullptr);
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
            nonZero += r.value ? r.length : 0;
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
    s.printer.outputFormat = "pwmb";
    std::vector<std::uint8_t> file;
    const auto err = ac::write(exportOf(s), file);
    ASSERT_TRUE(err);
    EXPECT_NE(err->find("pwmb"), std::string::npos);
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
}
