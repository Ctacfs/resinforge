#include "mesh_generators.hpp"
#include "test_env.hpp"

#include "resintinker/core/thumbnail.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>

namespace core = resintinker::core;
namespace test = resintinker::test;

namespace {

int alphaAt(const core::RgbaImage& img, int x, int y)
{
    return img.pixels[(std::size_t(y) * std::size_t(img.width) + std::size_t(x)) * 4 + 3];
}

int coveredPixels(const core::RgbaImage& img)
{
    int n = 0;
    for (std::size_t i = 3; i < img.pixels.size(); i += 4) {
        n += img.pixels[i] > 0 ? 1 : 0;
    }
    return n;
}

} // namespace

TEST(Thumbnail, EmptyInputIsTransparent)
{
    const auto img = core::renderThumbnail({});
    EXPECT_EQ(img.width, 256);
    EXPECT_EQ(img.height, 192);
    EXPECT_EQ(coveredPixels(img), 0);
}

TEST(Thumbnail, SphereIsCenteredFittedAndShaded)
{
    const core::Mesh sphere = test::makeSphere(5000, 20.0f);
    const core::ThumbnailPart part{sphere.positions()};
    core::ThumbnailOptions o;
    o.width = 200;
    o.height = 200;
    const auto img = core::renderThumbnail({&part, 1}, o);
    // Centered: the middle is covered, the corners are not.
    EXPECT_EQ(alphaAt(img, 100, 100), 255);
    EXPECT_EQ(alphaAt(img, 2, 2), 0);
    EXPECT_EQ(alphaAt(img, 197, 197), 0);
    // Fitted with a 6 % margin: the disc's diameter is ~88 % of the image (area ≈ π/4 · 176²).
    const double expected = 3.14159 / 4 * 176.0 * 176.0;
    EXPECT_NEAR(coveredPixels(img), expected, expected * 0.05);
    // Shaded, not flat: brightness varies over the disc.
    int lo = 255, hi = 0;
    for (int y = 40; y < 160; y += 10) {
        const int v = img.pixels[(std::size_t(y) * 200 + 100) * 4];
        lo = std::min(lo, v), hi = std::max(hi, v);
    }
    EXPECT_GT(hi - lo, 30);
}

TEST(Thumbnail, TransformsMoveAndScaleParts)
{
    const core::Mesh sphere = test::makeSphere(2000, 10.0f);
    // Two spheres side by side along the screen's horizontal: both visible, separated by a gap.
    core::ThumbnailPart a{sphere.positions()};
    core::ThumbnailPart b{sphere.positions()};
    a.transform[3] = -30; // world X shifts left/right on screen for the default view
    b.transform[3] = 30;
    const core::ThumbnailPart parts[] = {a, b};
    core::ThumbnailOptions o;
    o.width = 300;
    o.height = 100;
    const auto img = core::renderThumbnail(parts, o);
    int runs = 0;
    bool inside = false;
    for (int x = 0; x < img.width; ++x) {
        const bool c = alphaAt(img, x, 50) > 0;
        runs += (c && !inside) ? 1 : 0;
        inside = c;
    }
    EXPECT_EQ(runs, 2);
}

TEST(Thumbnail, NearerSurfaceWins)
{
    // A small sphere in front of a big one (towards the eye) shows its own shading at the center.
    const core::Mesh big = test::makeSphere(4000, 20.0f);
    const core::Mesh small = test::makeSphere(4000, 5.0f);
    core::ThumbnailOptions o;
    o.width = 128;
    o.height = 128;
    o.color = {1, 1, 1};
    const core::Vec3 eye = core::normalize(o.viewDirection) * 30.0f;
    core::ThumbnailPart front{small.positions()};
    front.transform[3] = eye.x, front.transform[7] = eye.y, front.transform[11] = eye.z;
    const core::ThumbnailPart bigPart{big.positions()};
    const core::ThumbnailPart both[] = {bigPart, front};
    const core::ThumbnailPart reversed[] = {front, bigPart};
    const auto a = core::renderThumbnail(both, o);
    const auto b = core::renderThumbnail(reversed, o);
    EXPECT_EQ(a.pixels, b.pixels); // draw order does not matter
}

TEST(ThumbnailPerf, OneMillionTriangles)
{
    const core::Mesh sphere = test::makeSphere(1000000, 25.0f);
    const core::ThumbnailPart part{sphere.positions()};
    core::renderThumbnail({&part, 1}); // warm up
    const auto t0 = std::chrono::steady_clock::now();
    const auto img = core::renderThumbnail({&part, 1});
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("[ perf ] thumbnail of %zu triangles at %dx%d: %.1f ms\n", sphere.triangleCount(), img.width,
                img.height, ms);
    EXPECT_GT(coveredPixels(img), 1000);
#if defined(NDEBUG) && !defined(__SANITIZE_ADDRESS__)
    if (!test::onCi()) {
        EXPECT_LE(ms, 150.0); // budget in optimized builds on real hardware only
    }
#endif
}

TEST(Thumbnail, DenseMeshHasNoHoles)
{
    // Many triangles smaller than a pixel: drawing all of them covers the disc completely.
    const core::Mesh sphere = test::makeSphere(2000000, 20.0f);
    const core::ThumbnailPart part{sphere.positions()};
    core::ThumbnailOptions o;
    o.width = 100;
    o.height = 100;
    const auto img = core::renderThumbnail({&part, 1}, o);
    int holes = 0;
    for (int y = 30; y < 70; ++y) {
        for (int x = 30; x < 70; ++x) {
            holes += alphaAt(img, x, y) < 255 ? 1 : 0;
        }
    }
    EXPECT_EQ(holes, 0);
}
