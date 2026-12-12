#include "mesh_generators.hpp"

#include "resintinker/core/formats/ctb.hpp"
#include "resintinker/core/formats/registry.hpp"
#include "resintinker/core/printstats.hpp"
#include "resintinker/core/slicer.hpp"

#include <cmath>
#include <stdexcept>
#include <stop_token>

#include <gtest/gtest.h>

using namespace resintinker;
namespace ctb = core::ctb;

namespace {

core::PrinterProfile mars2Pro()
{
    for (const auto& b : core::builtinPrinters()) {
        if (b.id == "builtin:elegoo-mars-2-pro") {
            return b.profile;
        }
    }
    throw std::runtime_error("no Mars 2 Pro");
}

struct Sliced
{
    core::SliceResult result;
    core::ResinProfile resin;
    core::PrinterProfile printer;
    core::PrintStats stats;
};

// Asymmetric part (sphere with a handle towards +X) on the Mars 2 Pro.
Sliced sliceHandle(double layer = 0.2, int aa = 4)
{
    Sliced s;
    s.printer = mars2Pro();
    s.resin = core::genericMono4KResin();
    s.resin.layerHeightMm = layer;
    s.resin.antiAliasing = aa;
    core::SliceInput in = core::SliceInput::forPrinter(s.printer, layer, aa);
    in.objects.push_back({std::make_shared<const core::Mesh>(test::makeSphereWithHandle(20000, 10.0f)),
                          core::Mat3d::identity(),
                          {10, 0, 10}});
    s.result = *core::slice(in);
    std::vector<double> areas;
    for (std::size_t i = 0; i < s.result.layers.size(); ++i) {
        areas.push_back(s.result.layerAreaMm2(i));
    }
    s.stats = core::computeStats(s.resin, areas, layer);
    return s;
}

ctb::ExportInput exportOf(const Sliced& s, std::uint32_t version)
{
    ctb::ExportInput in;
    in.layers = &s.result;
    in.resin = s.resin;
    in.printer = s.printer;
    in.stats = s.stats;
    in.version = version;
    return in;
}

} // namespace

TEST(CtbRle, RunsAndGreyLevels)
{
    std::vector<std::uint8_t> img(1620 * 40, 0);
    for (int x = 100; x < 30000; ++x) { // run longer than 0x3fff: 3-byte length
        img[std::size_t(x)] = 255;
    }
    img[30001] = 128; // single grey pixel: no run length
    img[30002] = 3;   // 7-bit value 1
    img[30003] = 1;   // 7-bit value 0: dark
    const auto enc = ctb::encodeRle(img);
    std::vector<std::uint8_t> back(img.size());
    ASSERT_TRUE(ctb::decodeRle(enc.data(), enc.size(), back));
    EXPECT_EQ(back[99], 0);
    EXPECT_EQ(back[100], 255);
    EXPECT_EQ(back[29999], 255);
    EXPECT_EQ(back[30000], 0);
    EXPECT_EQ(back[30001], 129);
    EXPECT_EQ(back[30002], 3);
    EXPECT_EQ(back[30003], 0);
    // All white and all black images.
    for (const std::uint8_t v : {std::uint8_t(0), std::uint8_t(255)}) {
        std::vector<std::uint8_t> flat(1620 * 2560, v);
        const auto e = ctb::encodeRle(flat);
        EXPECT_LE(e.size(), 5u);
        std::vector<std::uint8_t> b(flat.size(), 7);
        ASSERT_TRUE(ctb::decodeRle(e.data(), e.size(), b));
        EXPECT_EQ(b, flat);
    }
    // Truncated run.
    const std::uint8_t bad[] = {0xff};
    EXPECT_FALSE(ctb::decodeRle(bad, 1, back));
}

TEST(CtbCrypt, SymmetricAndSeedZero)
{
    std::vector<std::uint8_t> data(1003);
    for (std::size_t i = 0; i < data.size(); ++i) {
        data[i] = std::uint8_t(i * 7);
    }
    auto copy = data;
    ctb::cryptLayer(0, 5, copy);
    EXPECT_EQ(copy, data);
    ctb::cryptLayer(123456, 5, copy);
    EXPECT_NE(copy, data);
    ctb::cryptLayer(123456, 5, copy);
    EXPECT_EQ(copy, data);
}

TEST(Ctb, RoundTripAllVersions)
{
    Sliced s = sliceHandle();
    s.resin.normalLift2HeightMm = 3;
    s.resin.normalLift2SpeedMmS = 4;
    s.resin.normalRetract2HeightMm = 2;
    s.resin.transitionLayers = 3;
    const int w = s.result.width, h = s.result.height;
    std::vector<std::uint8_t> src(std::size_t(w) * std::size_t(h));
    for (const std::uint32_t v : ctb::versions()) {
        SCOPED_TRACE(v);
        std::vector<std::uint8_t> file;
        ASSERT_FALSE(ctb::write(exportOf(s, v), file));
        std::string err;
        const auto f = ctb::read(file, &err);
        ASSERT_TRUE(f) << err;
        EXPECT_EQ(f->version, v);
        EXPECT_EQ(f->magic, v >= 4 ? ctb::kMagicCtbV4 : ctb::kMagicCtb);
        EXPECT_EQ(f->encryptionKey, 0u);
        EXPECT_EQ(f->resolutionX, 1620u);
        EXPECT_EQ(f->resolutionY, 2560u);
        EXPECT_FLOAT_EQ(f->bedX, 82.62f);
        EXPECT_FLOAT_EQ(f->bedZ, 160.0f);
        EXPECT_EQ(f->layerCount, s.result.layers.size());
        EXPECT_EQ(f->projector, 1u);
        EXPECT_FLOAT_EQ(f->exposure, float(s.resin.normalExposureS));
        EXPECT_FLOAT_EQ(f->bottomExposure, float(s.resin.bottomExposureS));
        EXPECT_EQ(f->bottomLayers, std::uint32_t(s.resin.bottomLayers));
        EXPECT_EQ(f->machineName, "Elegoo Mars 2 Pro");
        EXPECT_EQ(f->slicerAntiAliasLevel, 4u);
        EXPECT_EQ(f->antiAliasLevel, 1u);
        EXPECT_EQ(f->ppPadding4, v == 2 ? 0x1234u : 0u);
        EXPECT_FLOAT_EQ(f->retractSpeed, float(s.resin.retractSpeedMmS * 60));
        EXPECT_EQ(f->largePreview.width, 400);
        EXPECT_EQ(f->smallPreview.height, 125);
        // Two-stage lift and transition layers only from version 4; the total lift height in the tables.
        if (v >= 4) {
            EXPECT_TRUE(f->hasV4);
            EXPECT_FLOAT_EQ(f->liftHeight, float(s.resin.normalLiftHeightMm + 3));
            EXPECT_FLOAT_EQ(f->lift2Height, 3.0f);
            EXPECT_FLOAT_EQ(f->lift2Speed, 240.0f);
            EXPECT_FLOAT_EQ(f->retract2Height, 2.0f);
            EXPECT_EQ(f->transitionLayers, 3u);
            EXPECT_EQ(f->lastLayerIndex, f->layerCount - 1);
            EXPECT_EQ(f->disclaimer.size(), 320u);
        } else {
            EXPECT_FALSE(f->hasV4);
            EXPECT_FLOAT_EQ(f->liftHeight, float(s.resin.normalLiftHeightMm));
            EXPECT_FLOAT_EQ(f->lift2Height, 0.0f);
            EXPECT_EQ(f->transitionLayers, 0u);
        }
        const std::size_t firstNormal = std::size_t(s.resin.bottomLayers);
        EXPECT_FLOAT_EQ(f->layers[firstNormal].exposure,
                        float(v >= 4 ? std::nearbyint(core::layerExposure(s.resin, int(firstNormal)) * 100) / 100
                                     : s.resin.normalExposureS));
        EXPECT_EQ(f->layers[0].extended, v >= 3);
        if (v >= 3) {
            EXPECT_EQ(f->layers[0].tableSize, 84u);
            EXPECT_EQ(f->layers[0].totalSize, 84u + f->layers[0].size);
            EXPECT_FLOAT_EQ(f->layers.back().liftHeight, f->liftHeight);
        }
        // Images: rows from max Y, mirrored in X, 7-bit grey.
        for (std::size_t i = 0; i < f->layers.size(); i += 7) {
            const auto img = ctb::decodeLayer(*f, file, i);
            ASSERT_TRUE(img);
            s.result.layers[i].decode(src);
            std::size_t mismatches = 0;
            for (int y = 0; y < h; y += 2) {
                for (int x = 0; x < w; x += 2) {
                    const auto g =
                        std::uint8_t(src[std::size_t(h - 1 - y) * std::size_t(w) + std::size_t(w - 1 - x)] >> 1);
                    const std::uint8_t expected = g ? std::uint8_t((g << 1) | 1) : std::uint8_t{0};
                    mismatches += (*img)[std::size_t(y) * std::size_t(w) + std::size_t(x)] != expected;
                }
            }
            EXPECT_EQ(mismatches, 0u) << "layer " << i;
        }
    }
}

TEST(Ctb, CancelAndBadVersion)
{
    Sliced s = sliceHandle(0.5, 1);
    std::vector<std::uint8_t> file;
    std::stop_source stop;
    stop.request_stop();
    EXPECT_EQ(ctb::write(exportOf(s, 3), file, nullptr, stop.get_token()), "cancelled");
    EXPECT_TRUE(ctb::write(exportOf(s, 5), file).has_value());
    EXPECT_FALSE(ctb::read({1, 2, 3}));
}

TEST(Ctb, FormatLimitsPerVersion)
{
    namespace fm = core::formats;
    core::PrinterProfile p = mars2Pro();
    const fm::FormatInfo* f = fm::findFormat("ctb");
    ASSERT_NE(f, nullptr);
    EXPECT_EQ(fm::versionFor(*f, p), 3u);
    EXPECT_TRUE(p.unsupportedResinFields.empty());
    core::PrinterProfile e = fm::effectivePrinter(p);
    EXPECT_FALSE(e.supportsResinField("normalLift2HeightMm"));
    EXPECT_FALSE(e.supportsResinField("transitionLayers"));
    EXPECT_TRUE(e.supportsResinField("bottomLightOffS"));
    // The estimate uses a one-stage lift on version 3.
    core::ResinProfile r = core::genericMono4KResin();
    r.normalLiftHeightMm = 5;
    r.normalLift2HeightMm = 5;
    const core::ResinProfile adj = core::printerAdjusted(r, e);
    EXPECT_DOUBLE_EQ(adj.normalLift2HeightMm, 0.0);
    EXPECT_DOUBLE_EQ(adj.normalLiftHeightMm, 5.0);
    // Version 4 stores everything.
    p.formatVersion = 4;
    EXPECT_TRUE(fm::effectivePrinter(p).supportsResinField("normalLift2HeightMm"));
    // The profile's own entry wins.
    p.formatVersion = 3;
    p.unsupportedResinFields["bottomRetractSpeedMmS"] = "bottomLiftSpeedMmS";
    EXPECT_EQ(fm::effectivePrinter(p).unsupportedResinFields.at("bottomRetractSpeedMmS"), "bottomLiftSpeedMmS");
    EXPECT_TRUE(fm::formatUnsupported(core::photonMono4K()).empty());
}
