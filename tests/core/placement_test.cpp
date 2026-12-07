#include "mesh_generators.hpp"
#include "resinforge/core/history.hpp"
#include "resinforge/core/placement.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <gtest/gtest.h>
#include <random>
#include <vector>

using namespace resinforge::core;

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define RESINFORGE_HAS_ASAN 1
#endif
#endif
#ifndef RESINFORGE_HAS_ASAN
#define RESINFORGE_HAS_ASAN 0
#endif

namespace {
// True on CI runners (GitHub Actions sets CI). MSVC deprecates std::getenv (C4996).
[[maybe_unused]] bool onCi()
{
#ifdef _MSC_VER
    std::size_t size = 0;
    return getenv_s(&size, nullptr, 0, "CI") == 0 && size > 0;
#else
    return std::getenv("CI") != nullptr;
#endif
}
} // namespace

namespace {

// Axis-aligned box mesh (12 triangles) spanning [lo, hi].
std::vector<float> boxPositions(Vec3d lo, Vec3d hi)
{
    std::vector<float> p;
    auto v = [&](int i) {
        p.push_back(static_cast<float>((i & 1) ? hi.x : lo.x));
        p.push_back(static_cast<float>((i & 2) ? hi.y : lo.y));
        p.push_back(static_cast<float>((i & 4) ? hi.z : lo.z));
    };
    const int faces[12][3] = {{0, 1, 3}, {0, 3, 2}, {4, 6, 7}, {4, 7, 5}, {0, 4, 5}, {0, 5, 1},
                              {2, 3, 7}, {2, 7, 6}, {0, 2, 6}, {0, 6, 4}, {1, 5, 7}, {1, 7, 3}};
    for (const auto& f : faces) {
        for (int i : f) {
            v(i);
        }
    }
    return p;
}

void expectVecNear(Vec3d a, Vec3d b, double eps = 1e-9)
{
    EXPECT_NEAR(a.x, b.x, eps);
    EXPECT_NEAR(a.y, b.y, eps);
    EXPECT_NEAR(a.z, b.z, eps);
}

} // namespace

TEST(Mat3d, RotationIsRightHanded)
{
    expectVecNear(Mat3d::rotation(2, kPiD / 2) * Vec3d{1, 0, 0}, {0, 1, 0});
    expectVecNear(Mat3d::rotation(0, kPiD / 2) * Vec3d{0, 1, 0}, {0, 0, 1});
    expectVecNear(Mat3d::rotation(1, kPiD / 2) * Vec3d{0, 0, 1}, {1, 0, 0});
}

TEST(Mat3d, TransposeInvertsRotation)
{
    const Mat3d r = rotationFromEuler({10, 20, 30});
    EXPECT_TRUE(approxEqual(r * r.transposed(), Mat3d::identity()));
}

TEST(Euler, NormalizeDegrees)
{
    EXPECT_EQ(normalizeDegrees(0), 0);
    EXPECT_EQ(normalizeDegrees(-180), 180);
    EXPECT_EQ(normalizeDegrees(540), 180);
    EXPECT_EQ(normalizeDegrees(270), -90);
    EXPECT_EQ(normalizeDegrees(89.9999999999), 90);
    EXPECT_FALSE(std::signbit(normalizeDegrees(-0.0)));
}

TEST(Euler, RoundTripRandomAngles)
{
    std::mt19937 rng(42);
    std::uniform_real_distribution<double> ang(-179.0, 179.0), pitch(-89.0, 89.0);
    for (int i = 0; i < 1000; ++i) {
        const Vec3d e{ang(rng), pitch(rng), ang(rng)};
        expectVecNear(eulerFromRotation(rotationFromEuler(e)), e, 1e-7);
    }
}

TEST(Euler, GimbalLockKeepsRotation)
{
    for (double y : {90.0, -90.0}) {
        const Mat3d r = rotationFromEuler({30, y, 40});
        const Vec3d e = eulerFromRotation(r);
        EXPECT_EQ(e.x, 0.0);
        EXPECT_NEAR(e.y, y, 1e-9);
        EXPECT_TRUE(approxEqual(rotationFromEuler(e), r, 1e-9));
    }
}

TEST(Placement, QuickRotationsAreAboutPlateAxes)
{
    Placement p;
    p.rotateAboutPlateAxis(0, 90);
    expectVecNear(p.rotationDeg, {90, 0, 0});
    p.rotateAboutPlateAxis(2, 90); // after X: Z about the plate axis -> composes as Rz * Rx
    expectVecNear(p.rotationDeg, {90, 0, 90});
    p.rotateAboutPlateAxis(0, 90); // plate X again, not the model's own X
    const Mat3d expected =
        Mat3d::rotation(0, kPiD / 2) * Mat3d::rotation(2, kPiD / 2) * Mat3d::rotation(0, kPiD / 2);
    EXPECT_TRUE(approxEqual(rotationFromEuler(p.rotationDeg), expected, 1e-9));
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(p.rotationDeg[i], std::round(p.rotationDeg[i]))
            << "quick rotations should give whole angles";
    }
}

TEST(Placement, FullTurnReturnsToZero)
{
    Placement p;
    for (int i = 0; i < 4; ++i) {
        p.rotateAboutPlateAxis(1, 90);
    }
    EXPECT_EQ(p.rotationDeg, (Vec3d{0, 0, 0}));
    EXPECT_FALSE(p.hasDelta());
}

TEST(Placement, SolveCentersFootprintAndRestsOnPlate)
{
    const auto box = boxPositions({0, 0, 0}, {10, 20, 30});
    Placement p;
    p.position = {5, -7};
    const auto w = solvePlacement(p, box);
    expectVecNear(w.bounds.center(), {5, -7, 15});
    EXPECT_NEAR(w.bounds.min.z, 0, 1e-9);
    expectVecNear(w.bounds.size(), {10, 20, 30});
}

TEST(Placement, RotationAndScaleKeepFootprintCenter)
{
    const auto box = boxPositions({0, 0, 0}, {10, 20, 30});
    Placement p;
    p.position = {12, 3};
    p.rotationDeg = {90, 0, 0};
    p.scale = {2, 2, 2};
    const auto w = solvePlacement(p, box);
    EXPECT_NEAR(w.bounds.center().x, 12, 1e-9);
    EXPECT_NEAR(w.bounds.center().y, 3, 1e-9);
    EXPECT_NEAR(w.bounds.min.z, 0, 1e-9);
    expectVecNear(w.bounds.size(), {20, 60, 40}, 1e-6); // X 10, Y<-Z 30, Z<-Y 20, all doubled
}

TEST(Placement, ElevationOnlyWithoutKeepOnPlate)
{
    const auto box = boxPositions({0, 0, 0}, {1, 1, 1});
    Placement p;
    p.elevation = 5;
    EXPECT_NEAR(solvePlacement(p, box).bounds.min.z, 0, 1e-9);
    p.keepOnPlate = false;
    EXPECT_NEAR(solvePlacement(p, box).bounds.min.z, 5, 1e-9);
}

TEST(Placement, ApplyKeepsWorldTransform)
{
    const auto box = boxPositions({-3, 1, 2}, {10, 20, 30});
    Placement p;
    p.unit = ModelUnit::Centimeter;
    p.position = {4, 2};
    p.rotationDeg = {30, -20, 75};
    p.scale = {1.5, 0.5, 2};
    const auto before = solvePlacement(p, box);
    p.apply();
    EXPECT_FALSE(p.hasDelta());
    const auto after = solvePlacement(p, box);
    EXPECT_TRUE(approxEqual(before.linear, after.linear, 1e-9));
    expectVecNear(before.translation, after.translation, 1e-9);
    EXPECT_EQ(p.position, (Vec2d{4, 2})); // position untouched
}

TEST(Placement, ResetReturnsToBase)
{
    Placement p;
    p.rotationDeg = {90, 0, 0};
    p.apply();
    const Placement applied = p;
    p.rotateAboutPlateAxis(2, 45);
    p.scale = {2, 2, 2};
    p.reset();
    EXPECT_EQ(p, applied);
}

TEST(Placement, UnitScalesModel)
{
    const auto box = boxPositions({0, 0, 0}, {1, 2, 3});
    Placement p;
    p.unit = ModelUnit::Inch;
    expectVecNear(solvePlacement(p, box).bounds.size(), {25.4, 50.8, 76.2}, 1e-5);
}

TEST(Placement, ClampLimitsValues)
{
    Placement p;
    p.scale = {0.0, 1000.0, std::nan("")};
    p.elevation = -4;
    p.rotationDeg = {370, -190, 0};
    p.clamp();
    EXPECT_EQ(p.scale, (Vec3d{Placement::kMinScale, Placement::kMaxScale, 1.0}));
    EXPECT_EQ(p.elevation, 0.0);
    expectVecNear(p.rotationDeg, {10, 170, 0});
}

TEST(Bounds, MatchesNaiveReferenceOnLargeMesh)
{
    const Mesh mesh = resinforge::test::makeSphere(300'000, 25.0f);
    const auto& pos = mesh.positions();
    const Mat3d l = Mat3d::scale({1.2, 0.7, 2.0}) * rotationFromEuler({33, -12, 71});
    const Boundsd fast = transformedBounds(pos, l);
    Boundsd ref;
    for (std::size_t i = 0; i < pos.size(); i += 3) {
        const Vec3d w = l * Vec3d{pos[i], pos[i + 1], pos[i + 2]};
        if (!ref.valid) {
            ref.min = ref.max = w;
            ref.valid = true;
        }
        for (int a = 0; a < 3; ++a) {
            ref.min[a] = std::min(ref.min[a], w[a]);
            ref.max[a] = std::max(ref.max[a], w[a]);
        }
    }
    ASSERT_TRUE(fast.valid);
    expectVecNear(fast.min, ref.min, 0);
    expectVecNear(fast.max, ref.max, 0);
}

TEST(Bounds, EmptyIsInvalid)
{
    EXPECT_FALSE(transformedBounds({}, Mat3d::identity()).valid);
}

TEST(Volume, Violations)
{
    const BuildVolume vol{100, 50, 80};
    Boundsd b{{-10, -10, 0}, {10, 10, 20}, true};
    EXPECT_EQ(volumeViolations(b, vol), kInsideVolume);
    b.max.x = 51;
    b.min.y = -26;
    b.max.z = 81;
    EXPECT_EQ(volumeViolations(b, vol), kBeyondXMax | kBeyondYMin | kAboveTop);
}

TEST(BoundsPerf, TwoMillionTriangles)
{
    const Mesh mesh = resinforge::test::makeSphere(2'000'000);
    const Mat3d l = rotationFromEuler({30, 40, 50});
    (void)transformedBounds(mesh.positions(), l); // warm up
    double best = 1e9;
    for (int i = 0; i < 5; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        const auto b = transformedBounds(mesh.positions(), l);
        best = std::min(
            best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        ASSERT_TRUE(b.valid);
    }
    std::printf("[ perf ] transformedBounds: %zu triangles in %.2f ms (best of 5)\n", mesh.triangleCount(),
                best);
    RecordProperty("bounds_ms", std::to_string(best));
#if defined(NDEBUG) && !defined(__SANITIZE_ADDRESS__) && !RESINFORGE_HAS_ASAN
    if (!onCi()) {             // speed budgets are checked locally, not on shared CI runners
        EXPECT_LT(best, 50.0); // budget is 5 ms on the reference machine
    }
#endif
}

TEST(History, PushUndoRedo)
{
    History<int> h(0);
    EXPECT_FALSE(h.canUndo());
    h.push(1);
    h.push(2);
    EXPECT_TRUE(h.undo());
    EXPECT_EQ(h.current(), 1);
    EXPECT_TRUE(h.redo());
    EXPECT_EQ(h.current(), 2);
    EXPECT_FALSE(h.redo());
}

TEST(History, NewPushDropsRedo)
{
    History<int> h(0);
    h.push(1);
    h.undo();
    h.push(5);
    EXPECT_FALSE(h.canRedo());
    h.undo();
    EXPECT_EQ(h.current(), 0);
}

TEST(History, MergesSameKeyWithinWindow)
{
    using namespace std::chrono_literals;
    History<int> h(0);
    const auto t = History<int>::Clock::now();
    h.push(1, "x", t);
    h.push(2, "x", t + 500ms);
    h.push(3, "x", t + 900ms);
    h.undo();
    EXPECT_EQ(h.current(), 0);
    h.redo();
    h.push(4, "x", t + 3s); // outside the window
    h.undo();
    EXPECT_EQ(h.current(), 3);
}

TEST(History, DifferentKeysAndUnchangedStates)
{
    History<int> h(0);
    EXPECT_FALSE(h.push(0, "x"));
    h.push(1, "x");
    h.push(2, "y");
    h.undo();
    EXPECT_EQ(h.current(), 1);
    h.reset(7);
    EXPECT_FALSE(h.canUndo());
    EXPECT_EQ(h.current(), 7);
}
