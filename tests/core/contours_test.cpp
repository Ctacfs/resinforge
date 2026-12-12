#include "mesh_generators.hpp"
#include "resintinker/core/contours.hpp"
#include "test_env.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <gtest/gtest.h>
#include <numbers>

using namespace resintinker;
using core::Mat3d;
using core::Vec3d;

TEST(Contours, BoxWithAnInnerCavity)
{
    const auto mesh = test::merge(test::makeBox({-10, -10, 0}, {10, 10, 20}),
                                  test::makeBox({-7, -7, 3}, {7, 7, 17}, true));
    std::vector<core::ContourSegment> s;
    core::sliceContours(mesh, Mat3d::identity(), {}, 10.0, s);
    EXPECT_FALSE(s.empty());
    EXPECT_NEAR(core::contourArea(s), 400.0 - 196.0, 1e-6);
    s.clear();
    core::sliceContours(mesh, Mat3d::identity(), {}, 1.5, s); // below the cavity
    EXPECT_NEAR(core::contourArea(s), 400.0, 1e-6);
    s.clear();
    core::sliceContours(mesh, Mat3d::identity(), {}, 25.0, s); // above the box
    EXPECT_TRUE(s.empty());
}

TEST(Contours, SphereSectionAndTransforms)
{
    const auto mesh = test::makeSphere(200000, 20.0f);
    std::vector<core::ContourSegment> s;
    core::sliceContours(mesh, Mat3d::identity(), {}, 5.0, s);
    const double expected = std::numbers::pi * (400.0 - 25.0);
    EXPECT_NEAR(core::contourArea(s), expected, 0.01 * expected);
    // Scaled ×2 and moved up 40 mm: the section at z = 50 is the same latitude, 4× the area.
    s.clear();
    core::sliceContours(mesh, Mat3d::uniform(2.0), {3, 4, 40}, 50.0, s);
    EXPECT_NEAR(core::contourArea(s), 4 * expected, 0.04 * expected);
    // Mirrored: the area stays positive.
    s.clear();
    core::sliceContours(mesh, Mat3d::scale({-1, 1, 1}), {}, 5.0, s);
    EXPECT_NEAR(core::contourArea(s), expected, 0.01 * expected);
    for (const auto& seg : s) {
        EXPECT_NEAR(seg.a.z, 5.0, 1e-9);
    }
}

TEST(Contours, PerfTwoMillionTriangles)
{
    const auto mesh = test::makeSphere(2000000, 25.0f);
    std::vector<core::ContourSegment> s;
    const auto t0 = std::chrono::steady_clock::now();
    core::sliceContours(mesh, Mat3d::identity(), {}, 3.0, s);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("contours of %zu triangles: %.1f ms, %zu segments\n", mesh.triangleCount(), ms, s.size());
#if defined(NDEBUG) && !defined(__SANITIZE_ADDRESS__)
    if (!resintinker::test::onCi()) {
        EXPECT_LT(ms, 40.0); // the cursor section must show within 50 ms
    }
#endif
}
