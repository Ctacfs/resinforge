#include "mesh_generators.hpp"
#include "test_env.hpp"
#include "resintinker/core/islands.hpp"

#include <chrono>
#include <cstdio>
#include <gtest/gtest.h>

using namespace resintinker;
using core::Vec3d;

namespace {

// Synthetic slice: w × h pixels of 1 mm, layers given as strings ('#' lit, '+' half lit (127), '.' dark).
core::SliceResult synthetic(const std::vector<std::vector<std::string>>& layers)
{
    core::SliceResult r;
    r.height = static_cast<int>(layers[0].size());
    r.width = static_cast<int>(layers[0][0].size());
    r.layerHeightMm = 0.1;
    r.pixelWidthMm = 1;
    r.pixelDepthMm = 1;
    for (const auto& rows : layers) {
        core::LayerImage img(r.width, r.height);
        for (const std::string& row : rows) {
            std::vector<std::uint8_t> px;
            for (char ch : row) {
                px.push_back(ch == '#' ? 255 : ch == '+' ? 127 : 0);
            }
            img.appendRow(px);
        }
        r.layers.push_back(std::move(img));
    }
    return r;
}

} // namespace

TEST(Islands, SupportedLayersHaveNone)
{
    const auto s = synthetic({{"......", ".##...", ".##...", "......"},   //
                              {"......", "..##..", "..##..", "......"}}); // overlaps the layer below
    EXPECT_TRUE(core::findIslands(s).empty());
}

TEST(Islands, NewRegionInTheAirIsAnIsland)
{
    const auto s = synthetic(
        {{"........", ".##.....", ".##.....", "........"}, {"........", ".##..###", ".##..###", "........"}});
    const auto islands = core::findIslands(s);
    ASSERT_EQ(islands.size(), 1u);
    const auto& i = islands[0];
    EXPECT_EQ(i.layer, 1);
    EXPECT_EQ(i.pixels, 6);
    EXPECT_DOUBLE_EQ(i.areaMm2, 6.0);
    EXPECT_NEAR(i.z, 0.15, 1e-12);
    // Pixels x 5..7 (centers 5.5..7.5 → 6.5), y 1..2 (→ 2.0); image centered on the plate (8 × 4 mm).
    EXPECT_NEAR(i.center.x, 6.5 - 4.0, 1e-9);
    EXPECT_NEAR(i.center.y, 2.0 - 2.0, 1e-9);
}

TEST(Islands, ConnectedThroughRowsCountsOnce)
{
    // An L-shaped region (connected across rows) and a separate one: two islands over an empty layer 0... but
    // layer 0 has a dot elsewhere so the slice is not empty.
    const auto s = synthetic(
        {{"#.......", "........", "........", "........"}, {"........", ".##.....", "..#..##.", "..#....."}});
    const auto islands = core::findIslands(s);
    ASSERT_EQ(islands.size(), 2u);
    EXPECT_EQ(islands[0].pixels, 4); // sorted by x: the L first
    EXPECT_EQ(islands[1].pixels, 2);
}

TEST(Islands, RunsSpanningRowsAndThreshold)
{
    // Full-width rows: one image run spans several rows. Half-lit pixels (127) are below the threshold.
    const auto s = synthetic({{"++++", "....", "....", "...."},   // nothing lit at the threshold
                              {"####", "####", "....", "...."}}); // island (layer 0 is only half lit)
    const auto islands = core::findIslands(s);
    ASSERT_EQ(islands.size(), 1u);
    EXPECT_EQ(islands[0].pixels, 8);
    core::IslandOptions lowThreshold;
    lowThreshold.threshold = 100;
    EXPECT_TRUE(core::findIslands(s, lowThreshold).empty()); // now layer 0 supports it
}

TEST(Islands, MinimumSize)
{
    const auto s = synthetic({{"#.....", "......", "......"}, {"#.....", "...#..", "......"}});
    EXPECT_TRUE(core::findIslands(s).empty()); // 1 px < default 2
    core::IslandOptions one;
    one.minPixels = 1;
    EXPECT_EQ(core::findIslands(s, one).size(), 1u);
}

TEST(Islands, LiftedSphereWithAndWithoutColumn)
{
    core::SliceInput in;
    in.resolutionX = 500;
    in.resolutionY = 500;
    in.screenWidthMm = 50;
    in.screenDepthMm = 50;
    in.layerHeightMm = 0.1;
    in.antiAliasing = 1;
    core::Mesh sphere = test::makeSphere(20000, 8.0f);
    sphere.placeOnPlate();
    const auto mesh = std::make_shared<const core::Mesh>(std::move(sphere));
    const Vec3d lift{3.0, -2.0, 5.0};
    in.objects.push_back({mesh, core::Mat3d::identity(), lift});
    const auto bare = core::slice(in);
    ASSERT_TRUE(bare);
    const auto islands = core::findIslands(*bare);
    ASSERT_EQ(islands.size(), 1u); // the lowest point of the sphere
    EXPECT_NEAR(islands[0].z, 5.0, 0.2);
    EXPECT_NEAR(islands[0].center.x, 3.0, 0.3);
    EXPECT_NEAR(islands[0].center.y, -2.0, 0.3);
    // A column from the plate into the sphere bottom: supported, no island. (Its own first layer is on the
    // plate.)
    in.objects.push_back(
        {std::make_shared<const core::Mesh>(test::makeBox({2.5f, -2.5f, 0.0f}, {3.5f, -1.5f, 5.6f})),
         core::Mat3d::identity(),
         {}});
    const auto supported = core::slice(in);
    ASSERT_TRUE(supported);
    EXPECT_TRUE(core::findIslands(*supported).empty());
}

TEST(Islands, PerfThousandLayers)
{
    // Mono 4K screen, a 50 mm sphere at 0.05 mm: ~1000 layers.
    core::SliceInput in = core::SliceInput::forPrinter(core::photonMono4K(), 0.05, 4);
    core::Mesh sphere = test::makeSphere(200000, 25.0f);
    sphere.placeOnPlate();
    in.objects.push_back(
        {std::make_shared<const core::Mesh>(std::move(sphere)), core::Mat3d::identity(), {}});
    const auto t0 = std::chrono::steady_clock::now();
    const auto s = core::slice(in);
    const auto t1 = std::chrono::steady_clock::now();
    ASSERT_TRUE(s);
    const auto islands = core::findIslands(*s);
    const auto t2 = std::chrono::steady_clock::now();
    const double sliceMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const double islandMs = std::chrono::duration<double, std::milli>(t2 - t1).count();
    std::printf("[ perf ] islands: %zu layers sliced in %.0f ms, islands found in %.0f ms (%zu)\n",
                s->layers.size(), sliceMs, islandMs, islands.size());
    EXPECT_TRUE(islands.empty()); // a sphere on the plate grows from its first layer
#ifdef NDEBUG
    // Detection runs in every slice job (checks before export): at most 0.5 s on top of slicing.
    if (!resintinker::test::onCi()) {
        EXPECT_LE(islandMs, 500.0);
    }
#endif
}
