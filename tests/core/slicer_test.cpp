#include "mesh_generators.hpp"
#include "resintinker/core/layerimage.hpp"
#include "resintinker/core/slicer.hpp"
#include "test_env.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <gtest/gtest.h>
#include <numbers>
#include <thread>

using namespace resintinker;
using core::Mat3d;
using core::SliceInput;
using core::Vec3d;

namespace {

std::shared_ptr<const core::Mesh> share(core::Mesh m)
{
    return std::make_shared<const core::Mesh>(std::move(m));
}

// 1000 × 1000 px over 100 × 100 mm: 0.1 mm pixels, image centered on the plate.
SliceInput smallScreen(double layer = 0.5, int aa = 1)
{
    SliceInput in;
    in.resolutionX = 1000;
    in.resolutionY = 1000;
    in.screenWidthMm = 100;
    in.screenDepthMm = 100;
    in.layerHeightMm = layer;
    in.antiAliasing = aa;
    return in;
}

void add(SliceInput& in, std::shared_ptr<const core::Mesh> mesh, Vec3d t = {}, Mat3d m = Mat3d::identity())
{
    in.objects.push_back({std::move(mesh), m, t});
}

} // namespace

TEST(LayerImage, EncodeDecodeAndStats)
{
    core::LayerImage img(8, 3);
    const std::uint8_t r0[8] = {0, 0, 255, 255, 128, 0, 0, 0};
    img.appendDarkRows(1);
    img.appendRow(r0);
    img.appendRow(r0, 2, 5);
    std::vector<std::uint8_t> out(24, 7);
    img.decode(out);
    EXPECT_EQ(out[0], 0);
    EXPECT_EQ(out[8 + 2], 255);
    EXPECT_EQ(out[8 + 4], 128);
    EXPECT_EQ(out[16 + 3], 255);
    EXPECT_EQ(out[23], 0);
    EXPECT_EQ(img.pixel(4, 2), 128);
    EXPECT_NEAR(img.litPixels(), 2 * (2 + 128.0 / 255), 1e-9);
    EXPECT_EQ(img.minX(), 2);
    EXPECT_EQ(img.maxX(), 4);
    EXPECT_EQ(img.minY(), 1);
    EXPECT_EQ(img.maxY(), 2);
    EXPECT_LE(img.runs().size(), 9u);
}

TEST(Slicer, CubeLayersAndArea)
{
    SliceInput in = smallScreen(0.5, 1);
    add(in, share(test::makeBox({-5, -5, 0}, {5, 5, 10})));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    ASSERT_EQ(r->layers.size(), 20u);
    for (const auto& l : r->layers) {
        EXPECT_NEAR(l.litPixels(), 100.0 * 100.0, 1.0); // 10 × 10 mm at 0.1 mm
        EXPECT_EQ(l.minX(), 450);
        EXPECT_EQ(l.maxX(), 549);
        EXPECT_EQ(l.minY(), 450);
        EXPECT_EQ(l.maxY(), 549);
    }
    EXPECT_NEAR(r->layerAreaMm2(0), 100.0, 0.1);
}

namespace {
// Square pyramid: base 10 × 10 mm on the plate, apex at `top` (outward triangles).
core::Mesh pyramid(float top)
{
    const core::Vec3 a{-5, -5, 0}, b{5, -5, 0}, c{5, 5, 0}, d{-5, 5, 0}, t{0, 0, top};
    const core::Vec3 tris[6][3] = {{a, c, b}, {a, d, c}, {a, b, t}, {b, c, t}, {c, d, t}, {d, a, t}};
    std::vector<float> pos;
    for (const auto& tri : tris) {
        for (const auto& v : tri) {
            pos.insert(pos.end(), {v.x, v.y, v.z});
        }
    }
    return core::Mesh{std::move(pos)};
}
} // namespace

TEST(Slicer, SubPixelTopLayerDropped)
{
    // Layer 20 is cut at 10.25 mm: with the apex at 10.26 mm the section is ~0.01 mm wide (far below 1/16 of a
    // 0.1 mm pixel) and the layer is dropped; with the apex at 10.4 mm it is ~0.14 mm wide and kept.
    SliceInput in = smallScreen(0.5, 4);
    add(in, share(pyramid(10.26f)));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_EQ(r->layers.size(), 20u);
    SliceInput kept = smallScreen(0.5, 4);
    add(kept, share(pyramid(10.4f)));
    const auto k = core::slice(kept);
    ASSERT_TRUE(k);
    EXPECT_EQ(k->layers.size(), 21u);
}

TEST(Slicer, Mono4KCube)
{
    SliceInput in = SliceInput::forPrinter(core::photonMono4K(), 0.05, 4);
    add(in, share(test::makeBox({-5, -5, 0}, {5, 5, 10})));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_EQ(r->layers.size(), 200u);
    const auto& l = r->layers[100];
    EXPECT_NEAR(l.litPixels(), (10 / 0.035) * (10 / 0.035), 300.0);
    EXPECT_NEAR((l.minX() + l.maxX()) / 2.0, 1919.5, 1.0);
    EXPECT_NEAR((l.minY() + l.maxY()) / 2.0, 1199.5, 1.0);
}

TEST(Slicer, SphereAreaMatchesAnalytic)
{
    SliceInput in = smallScreen(1.0, 4);
    add(in, share(test::makeSphere(200000, 20.0f)), {0, 0, 20});
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    ASSERT_EQ(r->layers.size(), 40u);
    for (std::size_t i = 0; i < r->layers.size(); i += 7) {
        const double z = (double(i) + 0.5) - 20.0;
        const double expected = core::kPi * (400.0 - z * z); // mm², circle of the cross-section
        EXPECT_NEAR(r->layerAreaMm2(i), expected, expected * 0.01 + 0.5) << "layer " << i;
    }
}

TEST(Slicer, OverlapCountsOnce)
{
    SliceInput in = smallScreen(1.0, 1);
    auto box = share(test::makeBox({0, 0, 0}, {10, 10, 5}));
    add(in, box);
    add(in, box, {5, 0, 0}); // overlaps by 5 mm
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_NEAR(r->layerAreaMm2(2), 150.0, 0.5);
}

TEST(Slicer, NestedShellIsHollow)
{
    SliceInput in = smallScreen(1.0, 1);
    add(in, share(test::merge(test::makeBox({-10, -10, 0}, {10, 10, 10}),
                              test::makeBox({-5, -5, 2}, {5, 5, 8}, true))));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_NEAR(r->layerAreaMm2(0), 400.0, 0.5);         // below the cavity
    EXPECT_NEAR(r->layerAreaMm2(5), 400.0 - 100.0, 0.5); // through the cavity
    EXPECT_EQ(r->layers[5].pixel(500, 500), 0);
}

TEST(Slicer, InvertedMeshStillFills)
{
    SliceInput in = smallScreen(1.0, 1);
    add(in, share(test::makeBox({-5, -5, 0}, {5, 5, 3}, true)));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_NEAR(r->layerAreaMm2(1), 100.0, 0.5);
}

TEST(Slicer, AntiAliasedEdge)
{
    SliceInput in = smallScreen(1.0, 4);
    // Left edge at x = 0.05 mm: through the middle of pixel column 500.
    add(in, share(test::makeBox({0.05f, -5, 0}, {5, 5, 2})));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    const int v = r->layers[0].pixel(500, 500);
    EXPECT_NEAR(v, 128, 3);
    EXPECT_EQ(r->layers[0].pixel(501, 500), 255);
    EXPECT_EQ(r->layers[0].pixel(499, 500), 0);

    in.antiAliasing = 1;
    const auto hard = core::slice(in);
    ASSERT_TRUE(hard);
    const int h = hard->layers[0].pixel(500, 500);
    EXPECT_TRUE(h == 0 || h == 255);
}

TEST(Slicer, ClippedAtScreenEdge)
{
    SliceInput in = smallScreen(1.0, 1);
    add(in, share(test::makeBox({40, -5, 0}, {60, 5, 2}))); // half outside (+X edge at 50 mm)
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_NEAR(r->layerAreaMm2(0), 100.0, 0.5);
    EXPECT_EQ(r->layers[0].maxX(), 999);
}

TEST(Slicer, TransformApplied)
{
    SliceInput in = smallScreen(1.0, 1);
    // Scale ×2 in X, move +10 mm in X.
    add(in, share(test::makeBox({-5, -5, 0}, {5, 5, 4})), {10, 0, 0}, Mat3d::scale({2, 1, 1}));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_NEAR(r->layerAreaMm2(0), 200.0, 0.5);
    EXPECT_EQ(r->layers[0].minX(), 500);
    EXPECT_EQ(r->layers[0].maxX(), 699);
}

TEST(Slicer, ProgressAndEmptyInput)
{
    SliceInput empty = smallScreen();
    EXPECT_FALSE(core::slice(empty));
    SliceInput in = smallScreen(0.1, 1);
    add(in, share(test::makeBox({-5, -5, 0}, {5, 5, 10})));
    core::SliceProgress p;
    const auto r = core::slice(in, &p);
    ASSERT_TRUE(r);
    EXPECT_EQ(p.layersTotal.load(), 100);
    EXPECT_EQ(p.layersDone.load(), 100);
}

TEST(Slicer, Cancel)
{
    SliceInput in = SliceInput::forPrinter(core::photonMono4K(), 0.01, 8);
    add(in, share(test::makeSphere(400000, 30.0f)), {0, 0, 30});
    std::stop_source src;
    core::SliceProgress p;
    std::thread t([&] {
        while (p.layersDone.load() < 5) {
            std::this_thread::yield();
        }
        src.request_stop();
    });
    const auto t0 = std::chrono::steady_clock::now();
    const auto r = core::slice(in, &p, src.get_token());
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    t.join();
    EXPECT_FALSE(r);
    EXPECT_LT(p.layersDone.load(), p.layersTotal.load());
    RecordProperty("cancel_total_ms", int(ms));
}

#include "resintinker/core/printstats.hpp"

TEST(PrintStats, TimeEstimateMatchesSpecExample)
{
    core::ResinProfile r = core::genericMono4KResin(); // 6 × 35 s, lift 8 @ 1, normal 2.5 s, 6 @ 2, retract 3
    r.transitionLayers = 0;
    const double expected = 6 * (35 + 1.0 + 8 + 8 / 3.0) + 94 * (2.5 + 0.5 + 3 + 2);
    EXPECT_NEAR(core::printSeconds(r, 100), expected, 1e-9);
}

TEST(PrintStats, ElapsedTimeToALayer)
{
    core::ResinProfile r = core::genericMono4KResin();
    r.transitionLayers = 0;
    const auto e = core::elapsedSeconds(r, 100);
    ASSERT_EQ(e.size(), 100u);
    // Layer 10 (index 9) is finished after 6 bottom layers and 4 normal ones.
    EXPECT_NEAR(e[9], 6 * (35 + 1.0 + 8 + 8 / 3.0) + 4 * (2.5 + 0.5 + 3 + 2), 1e-9);
    EXPECT_DOUBLE_EQ(e.back(), core::printSeconds(r, 100));
    EXPECT_TRUE(std::is_sorted(e.begin(), e.end()));
    EXPECT_TRUE(core::elapsedSeconds(r, 0).empty());
    EXPECT_EQ(core::printSeconds(r, 0), 0.0);
}

TEST(PrintStats, UnsupportedBottomOptionUsesTheNormalValue)
{
    core::ResinProfile r = core::genericMono4KResin();
    r.transitionLayers = 0;
    r.bottomLightOffS = 5;
    r.normalLightOffS = 1;
    const core::ResinProfile adjusted = core::printerAdjusted(r, core::photonMono4K());
    EXPECT_EQ(adjusted.bottomLightOffS, 1.0);
    EXPECT_EQ(adjusted.bottomLiftHeightMm, r.bottomLiftHeightMm); // supported: unchanged
    // Spec example: 1 s of light-off for every layer, bottom layers included.
    const double expected = 6 * (35 + 1.0 + 8 + 8 / 3.0) + 94 * (2.5 + 1.0 + 3 + 2);
    EXPECT_NEAR(core::printSeconds(adjusted, 100), expected, 1e-9);
    core::PrinterProfile all = core::photonMono4K();
    all.unsupportedResinFields.clear();
    EXPECT_EQ(core::printerAdjusted(r, all), r);
}

TEST(PrintStats, TwoStageMotion)
{
    core::ResinProfile r = core::genericMono4KResin();
    // Spec example: up 2 mm at 1 mm/s + 4 mm at 4 mm/s; down 4 mm at 5 mm/s + 2 mm at 2 mm/s.
    r.normalLiftHeightMm = 2;
    r.normalLiftSpeedMmS = 1;
    r.normalLift2HeightMm = 4;
    r.normalLift2SpeedMmS = 4;
    r.retractSpeedMmS = 5;
    r.normalRetract2HeightMm = 2;
    r.retract2SpeedMmS = 2;
    const core::MotionSeconds m = core::layerMotionSeconds(r, false);
    EXPECT_NEAR(m.up + m.down, 4.8, 1e-9);
    // One stage with equal retract speeds: the movement of before (h/v + h/r), whatever retract height 2 says.
    const core::ResinProfile g = core::genericMono4KResin();
    const core::MotionSeconds b = core::layerMotionSeconds(g, true);
    EXPECT_NEAR(b.up + b.down, 8 / 1.0 + 8 / 3.0, 1e-9);
    // Retract height 2 is clamped to the total lift.
    r.normalRetract2HeightMm = 50;
    EXPECT_NEAR(core::layerMotionSeconds(r, false).down, 6 / 2.0, 1e-9);
}

TEST(PrintStats, MonoRetractMirrorsTheLift)
{
    // User example: lift 10 mm slowly + 10 mm fast; the resin asks for 15 mm fast + 5 mm slow coming back.
    core::ResinProfile r = core::genericMono4KResin();
    r.normalLiftHeightMm = 10;
    r.normalLiftSpeedMmS = 1;
    r.normalLift2HeightMm = 10;
    r.normalLift2SpeedMmS = 5;
    r.retractSpeedMmS = 5;
    r.normalRetract2HeightMm = 5;
    r.retract2SpeedMmS = 1;
    EXPECT_NEAR(core::layerMotionSeconds(r, false).down, 15 / 5.0 + 5 / 1.0, 1e-9);
    // The Mono 4K's profile: retract height 2 → the first lift height (10 mm fast, then 10 mm slow).
    const core::ResinProfile mono = core::printerAdjusted(r, core::photonMono4K());
    EXPECT_EQ(mono.normalRetract2HeightMm, 10.0);
    EXPECT_NEAR(core::layerMotionSeconds(mono, false).down, 10 / 5.0 + 10 / 1.0, 1e-9);
}

TEST(PrintStats, TransitionLayersInterpolate)
{
    core::ResinProfile r = core::genericMono4KResin();
    r.bottomLayers = 2;
    r.bottomExposureS = 30;
    r.normalExposureS = 2;
    r.transitionLayers = 3;
    EXPECT_DOUBLE_EQ(core::layerExposure(r, 1), 30);
    EXPECT_DOUBLE_EQ(core::layerExposure(r, 2), 23);
    EXPECT_DOUBLE_EQ(core::layerExposure(r, 3), 16);
    EXPECT_DOUBLE_EQ(core::layerExposure(r, 4), 9);
    EXPECT_DOUBLE_EQ(core::layerExposure(r, 5), 2);
}

TEST(PrintStats, VolumeOfSlicedCube)
{
    SliceInput in = smallScreen(0.5, 1);
    add(in, share(test::makeBox({-5, -5, 0}, {5, 5, 10})));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    std::vector<double> areas;
    for (std::size_t i = 0; i < r->layers.size(); ++i) {
        areas.push_back(r->layerAreaMm2(i));
    }
    const auto s = core::computeStats(core::genericMono4KResin(), areas, r->layerHeightMm);
    EXPECT_EQ(s.layers, 20);
    EXPECT_NEAR(s.heightMm, 10.0, 1e-9);
    EXPECT_NEAR(s.volumeMl, 1.0, 0.01);
    EXPECT_NEAR(s.largestAreaMm2, 100.0, 0.1);
}

// Budget (reference machine): 1 M triangles, 50 mm tall, 0.05 mm layers (1000), Mono 4K, AA 4: <= 10 s, <=
// 300 MB.
// 10 × 10 mm block with a 4 × 4 mm square hole through it (0.1 mm pixels, AA 4).
SliceInput blockWithHole(double xy, double foot = 0, int bottom = 0)
{
    SliceInput in = smallScreen(1.0, 4);
    in.xyCompensationMm = xy;
    in.elephantFootMm = foot;
    in.bottomLayers = bottom;
    add(in, share(test::merge(test::makeBox({-5, -5, 0}, {5, 5, 5}),
                              test::makeBox({-2, -2, -1}, {2, 2, 6}, true))));
    return in;
}

TEST(SizeCompensation, GrowsOuterAndShrinksHole)
{
    const double r = 0.5;
    const auto res = core::slice(blockWithHole(r));
    ASSERT_TRUE(res);
    const auto& l = res->layers[2];
    EXPECT_EQ(l.minX(), 445); // 11 mm wide
    EXPECT_EQ(l.maxX(), 554);
    EXPECT_EQ(l.pixel(500, 500), 0);
    EXPECT_EQ(l.pixel(500 + 14, 500), 0);   // hole now 3 mm: x in [485, 515)
    EXPECT_EQ(l.pixel(500 + 16, 500), 255); // former hole edge (520) is solid
    // Outer square with rounded corners minus the smaller square hole.
    const double outer = (10 + 2 * r) * (10 + 2 * r) - (4 - std::numbers::pi) * r * r;
    EXPECT_NEAR(res->layerAreaMm2(2), outer - 3.0 * 3.0, 0.15);
}

TEST(SizeCompensation, ShrinksOuterAndGrowsHole)
{
    const double r = 0.5;
    const auto res = core::slice(blockWithHole(-r));
    ASSERT_TRUE(res);
    const auto& l = res->layers[2];
    EXPECT_EQ(l.minX(), 455); // 9 mm wide
    EXPECT_EQ(l.maxX(), 544);
    EXPECT_EQ(l.pixel(500 + 24, 500), 0);   // hole now 5 mm: x in [475, 525)
    EXPECT_EQ(l.pixel(500 + 26, 500), 255);
    const double hole = 5.0 * 5.0 - (4 - std::numbers::pi) * r * r;
    EXPECT_NEAR(res->layerAreaMm2(2), 9.0 * 9.0 - hole, 0.15);
}

TEST(SizeCompensation, ElephantFootOnBottomLayersOnly)
{
    const auto res = core::slice(blockWithHole(0, 0.5, 2));
    ASSERT_TRUE(res);
    ASSERT_GE(res->layers.size(), 5u);
    const double shrunk = 9.0 * 9.0 - (25.0 - (4 - std::numbers::pi) * 0.25);
    EXPECT_NEAR(res->layerAreaMm2(0), shrunk, 0.15);
    EXPECT_NEAR(res->layerAreaMm2(1), shrunk, 0.15);
    EXPECT_NEAR(res->layerAreaMm2(2), 100.0 - 16.0, 0.05);
    EXPECT_EQ(res->layers[1].minX(), 455);
    EXPECT_EQ(res->layers[2].minX(), 450);
}

TEST(SizeCompensation, ZeroLeavesLayersUnchanged)
{
    SliceInput plain = blockWithHole(0);
    SliceInput zero = blockWithHole(0, 0, 6); // bottom layers without a foot: no change
    const auto a = core::slice(plain);
    const auto b = core::slice(zero);
    ASSERT_TRUE(a && b);
    std::vector<std::uint8_t> da(1000 * 1000), db(1000 * 1000);
    for (std::size_t i = 0; i < a->layers.size(); ++i) {
        a->layers[i].decode(da);
        b->layers[i].decode(db);
        EXPECT_EQ(da, db) << "layer " << i;
    }
}

TEST(SlicerPerf, OneMillionTrianglesWithCompensation)
{
    SliceInput in = SliceInput::forPrinter(core::photonMono4K(), 0.05, 4);
    add(in, share(test::makeSphere(1000000, 25.0f)), {0, 0, 25});
    const auto plain = core::slice(in);
    in.xyCompensationMm = 0.05;
    in.elephantFootMm = 0.1;
    in.bottomLayers = 6;
    const auto comp = core::slice(in);
    ASSERT_TRUE(plain && comp);
    const double ratio = comp->seconds / plain->seconds;
    std::printf("[ perf ] slice with size compensation: %.2f s vs %.2f s without (×%.2f)\n", comp->seconds,
                plain->seconds, ratio);
    if (!resintinker::test::onCi()) {
        EXPECT_LE(ratio, 2.5);
    }
}

TEST(SlicerPerf, OneMillionTriangles)
{
    SliceInput in = SliceInput::forPrinter(core::photonMono4K(), 0.05, 4);
    add(in, share(test::makeSphere(1000000, 25.0f)), {0, 0, 25});
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_EQ(r->layers.size(), 1000u);
    std::printf(
        "[ perf ] slice: 1M triangles, %zu layers, Mono 4K AA4 in %.2f s, %.1f MB layers, %u threads\n",
        r->layers.size(), r->seconds, double(r->memoryBytes()) / 1e6, std::thread::hardware_concurrency());
}
