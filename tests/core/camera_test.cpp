#include "resintinker/core/camera.hpp"

#include <gtest/gtest.h>

#include <cmath>

using namespace resintinker::core;

namespace {
constexpr float kEps = 1e-3f;

void expectNear(Vec3 a, Vec3 b, float eps = kEps)
{
    EXPECT_NEAR(a.x, b.x, eps);
    EXPECT_NEAR(a.y, b.y, eps);
    EXPECT_NEAR(a.z, b.z, eps);
}

// Direction from the eye to `p` expressed in camera space (what determines the screen position).
Vec3 cameraSpaceDir(const OrbitCamera& cam, Vec3 p)
{
    const Vec3 d = normalize(p - cam.eye());
    return {dot(d, cam.right()), dot(d, cam.up()), dot(d, cam.forward())};
}
} // namespace

TEST(OrbitCamera, BasisIsOrthonormalAndZUp)
{
    OrbitCamera cam;
    EXPECT_NEAR(length(cam.right()), 1.0f, kEps);
    EXPECT_NEAR(dot(cam.right(), cam.up()), 0.0f, kEps);
    EXPECT_NEAR(dot(cam.up(), cam.forward()), 0.0f, kEps);
    EXPECT_NEAR(cam.right().z, 0.0f, kEps); // no roll
    EXPECT_GT(cam.up().z, 0.0f);
}

TEST(OrbitCamera, SetViewDirectionLooksAtTarget)
{
    OrbitCamera cam;
    cam.setViewDirection({0, -1, 0});
    cam.setDistance(100);
    expectNear(cam.eye(), {0, -100, 0});
    expectNear(cam.forward(), {0, 1, 0});
    expectNear(cam.up(), {0, 0, 1});
}

TEST(OrbitCamera, OrbitKeepsDistanceAndTarget)
{
    OrbitCamera cam;
    cam.setTarget({5, 5, 5});
    cam.setDistance(80);
    cam.orbit(0.7f, -0.3f);
    EXPECT_NEAR(length(cam.eye() - cam.target()), 80.0f, 1e-2f);
    expectNear(cam.target(), {5, 5, 5});
    EXPECT_NEAR(cam.right().z, 0.0f, kEps); // turntable orbit never introduces roll
}

TEST(OrbitCamera, ZoomTowardsKeepsPointOnScreen)
{
    OrbitCamera cam;
    cam.setDistance(200);
    const Vec3 p{30, -10, 15};
    const Vec3 before = cameraSpaceDir(cam, p);
    cam.zoomTowards(p, 0.5f);
    EXPECT_NEAR(cam.distance(), 100.0f, 1e-3f);
    expectNear(cameraSpaceDir(cam, p), before);
}

TEST(OrbitCamera, FitContainsBoundingSphere)
{
    OrbitCamera cam;
    Aabb box;
    box.extend({-50, -30, 0});
    box.extend({50, 30, 80});
    for (float aspect : {0.5f, 1.0f, 2.0f}) {
        cam.fit(box, aspect);
        expectNear(cam.target(), box.center());
        const float halfFovY = cam.fovY() / 2;
        const float halfFovX = std::atan(std::tan(halfFovY) * aspect);
        const float angular = std::asin(box.radius() / cam.distance());
        EXPECT_LE(angular, std::min(halfFovX, halfFovY)) << "aspect " << aspect;
    }
}

TEST(OrbitCamera, CenterRayIsForwardAndHitsPlate)
{
    OrbitCamera cam;
    cam.setTarget({10, 20, 0});
    const Ray ray = cam.rayThroughNdc(0, 0, 1.5f);
    expectNear(ray.direction, cam.forward());
    const auto hit = intersectPlaneZ(ray);
    ASSERT_TRUE(hit.has_value());
    expectNear(*hit, {10, 20, 0}, 1e-2f);
}

TEST(OrbitCamera, RayAwayFromPlaneHasNoHit)
{
    EXPECT_FALSE(intersectPlaneZ({{0, 0, 10}, {0, 0, 1}}).has_value());
    EXPECT_FALSE(intersectPlaneZ({{0, 0, 10}, {1, 0, 0}}).has_value());
}

TEST(OrbitCamera, ClipPlanesCoverScene)
{
    OrbitCamera cam;
    Aabb box;
    box.extend({-60, -40, 0});
    box.extend({60, 40, 160});
    cam.fit(box, 1.0f);
    const auto [n, f] = cam.clipPlanes(box);
    EXPECT_GT(n, 0.0f);
    EXPECT_LT(n, f);
    const float d = length(box.center() - cam.eye());
    EXPECT_LE(n, d - box.radius() + 1e-2f);
    EXPECT_GE(f, d + box.radius());
}

TEST(OrbitCamera, PanMovesTargetInViewPlane)
{
    OrbitCamera cam;
    const Vec3 t0 = cam.target();
    cam.pan(10, 5);
    const Vec3 delta = cam.target() - t0;
    EXPECT_NEAR(dot(delta, cam.forward()), 0.0f, kEps);
    EXPECT_NEAR(length(delta), std::sqrt(125.0f), kEps);
}

TEST(OrbitCamera, OrbitDoesNotTipOverThePoles)
{
    OrbitCamera cam;
    for (int i = 0; i < 100; ++i) {
        cam.orbit(0.0f, -0.1f); // keep pitching towards the top view
    }
    EXPECT_GT(cam.up().z, 0.0f);
    EXPECT_LT(cam.forward().z, 0.0f); // still looking down at the plate
}

TEST(OrbitCamera, UpsideDownCameraCanPitchBack)
{
    // Free 6-DoF rotation (SpaceMouse with roll) can leave the camera upside down, e.g. below the plate.
    OrbitCamera cam;
    cam.rotateLocal(0.0f, 0.0f, kPi); // roll over
    ASSERT_LT(cam.up().z, 0.0f);
    const float before = cam.up().z;
    // One of the two pitch directions must be accepted and move the up vector towards +Z.
    OrbitCamera a = cam;
    OrbitCamera b = cam;
    a.orbit(0.0f, 0.2f);
    b.orbit(0.0f, -0.2f);
    EXPECT_GT(std::max(a.up().z, b.up().z), before);
    // Pitching back step by step eventually restores an upright camera.
    OrbitCamera& rec = a.up().z > before ? a : b;
    const float dir = a.up().z > before ? 0.2f : -0.2f;
    for (int i = 0; i < 40 && rec.up().z <= 0.01f; ++i) {
        rec.orbit(0.0f, dir);
    }
    EXPECT_GT(rec.up().z, 0.0f);
}

TEST(OrbitCamera, LocalRotationMatchesOrbitForLevelCamera)
{
    OrbitCamera level;
    level.setViewDirection({0.0f, -1.0f, 0.0f}); // horizontal view, up = +Z
    OrbitCamera viaOrbit = level;
    OrbitCamera viaLocal = level;
    viaOrbit.orbit(0.05f, 0.03f);
    viaLocal.rotateLocal(0.03f, 0.05f, 0.0f);
    const Vec3 d = viaOrbit.forward() - viaLocal.forward();
    EXPECT_LT(length(d), 2e-3f);
}

TEST(OrbitCamera, DollyInNeverStalls)
{
    // Repeated zoom-in steps (as from a held SpaceMouse cap) keep moving the eye forward by a usable amount.
    OrbitCamera cam;
    cam.setDistance(200.0f);
    Vec3 eye = cam.eye();
    for (int i = 0; i < 400; ++i) {
        cam.dolly(0.9f);
        const float moved = length(cam.eye() - eye);
        ASSERT_GT(moved, 0.4f) << "step " << i;
        eye = cam.eye();
    }
    EXPECT_GE(cam.distance(), 0.5f);
    // The view direction is unchanged and zooming out still works.
    const float d = cam.distance();
    cam.dolly(1.5f);
    EXPECT_GT(cam.distance(), d);
}

TEST(OrbitCamera, DollyFarAwayIsMultiplicative)
{
    OrbitCamera cam;
    cam.setDistance(300.0f);
    const Vec3 target = cam.target();
    cam.dolly(0.5f);
    EXPECT_NEAR(cam.distance(), 150.0f, 1e-3f);
    EXPECT_EQ(cam.target(), target);
}

TEST(OrbitCamera, CloseRangeFloor)
{
    OrbitCamera cam;
    cam.setCloseRange(15.0f);
    cam.setDistance(15.0f);
    Vec3 eye = cam.eye();
    cam.dolly(0.9f);
    const float stepAtFloor = length(cam.eye() - eye);
    cam.setDistance(2.0f);
    eye = cam.eye();
    cam.dolly(0.9f);
    EXPECT_NEAR(length(cam.eye() - eye), stepAtFloor, 1e-3f);
    EXPECT_FLOAT_EQ(cam.speedDistance(), 15.0f);
    EXPECT_NEAR(cam.worldPerPixelAtTarget(1000.0f), [&] {
        OrbitCamera far;
        far.setDistance(15.0f);
        return far.worldPerPixelAtTarget(1000.0f);
    }(), 1e-6f);
    cam.setDistance(200.0f);
    EXPECT_FLOAT_EQ(cam.speedDistance(), 200.0f);
}

namespace {
bool vecNear(Vec3 a, Vec3 b, float eps) { return length(a - b) < eps; }
} // namespace

TEST(OrbitCamera, SetPivotKeepsTheView)
{
    OrbitCamera cam;
    cam.setDistance(200.0f);
    const Vec3 eye = cam.eye();
    const Vec3 fwd = cam.forward();
    const Vec3 p = cam.target() + cam.right() * 20.0f + cam.up() * 10.0f - fwd * 30.0f; // off-axis
    cam.setPivot(p);
    ASSERT_TRUE(cam.pivot().has_value());
    EXPECT_TRUE(vecNear(cam.eye(), eye, 1e-3f));
    EXPECT_TRUE(vecNear(cam.forward(), fwd, 1e-6f));
    EXPECT_NEAR(cam.distance(), dot(p - eye, fwd), 1e-3f);
    EXPECT_TRUE(vecNear(cam.orbitCenter(), p, 1e-6f));
}

TEST(OrbitCamera, RotationTurnsAroundThePivot)
{
    OrbitCamera cam;
    cam.setDistance(200.0f);
    const Vec3 p = cam.target() + cam.right() * 25.0f;
    cam.setPivot(p);
    const float before = length(cam.eye() - p);
    // Direction from the eye to the pivot, in camera-local terms, must not change: the pivot stays put
    // on screen while orbiting and rotating.
    auto local = [&] {
        const Vec3 d = normalize(p - cam.eye());
        return Vec3{dot(d, cam.right()), dot(d, cam.up()), dot(d, cam.forward())};
    };
    const Vec3 l0 = local();
    cam.orbit(0.4f, 0.2f);
    EXPECT_NEAR(length(cam.eye() - p), before, 1e-2f);
    EXPECT_TRUE(vecNear(local(), l0, 1e-4f));
    cam.rotateLocal(0.1f, -0.3f, 0.2f);
    EXPECT_NEAR(length(cam.eye() - p), before, 1e-2f);
    EXPECT_TRUE(vecNear(local(), l0, 1e-4f));
    ASSERT_TRUE(cam.pivot().has_value());
}

TEST(OrbitCamera, DollyMovesTowardsThePivotAndPassesIt)
{
    OrbitCamera cam;
    cam.setCloseRange(15.0f);
    cam.setDistance(200.0f);
    const Vec3 p = cam.target() + cam.right() * 30.0f;
    cam.setPivot(p);
    const Vec3 dir0 = normalize(p - cam.eye());
    cam.dolly(0.5f);
    EXPECT_TRUE(vecNear(normalize(p - cam.eye()), dir0, 1e-4f)); // straight towards the pivot
    Vec3 eye = cam.eye();
    for (int i = 0; i < 200; ++i) {
        cam.dolly(0.9f);
        ASSERT_GT(length(cam.eye() - eye), 0.4f) << "step " << i;
        eye = cam.eye();
    }
    EXPECT_FALSE(cam.pivot().has_value()); // passed it
}

TEST(OrbitCamera, FitAndResetClearThePivot)
{
    OrbitCamera cam;
    cam.setPivot(cam.target() + Vec3{5, 0, 0});
    cam.fit(Aabb{{-10, -10, -10}, {10, 10, 10}, true}, 1.5f);
    EXPECT_FALSE(cam.pivot().has_value());
    cam.setPivot(cam.target() + Vec3{5, 0, 0});
    cam.setViewDirection({0, -1, 1});
    EXPECT_FALSE(cam.pivot().has_value());
}

TEST(OrbitCamera, StateRoundTrip)
{
    OrbitCamera a;
    a.setTarget({1, 2, 3});
    a.setDistance(150);
    a.setViewDirection({1, -1, 0.5f});
    a.setPivot({4, 5, 6});
    OrbitCamera b;
    b.setState(a.state());
    EXPECT_FLOAT_EQ(b.distance(), a.distance());
    EXPECT_FLOAT_EQ(b.eye().x, a.eye().x);
    EXPECT_FLOAT_EQ(b.eye().z, a.eye().z);
    ASSERT_TRUE(b.pivot().has_value());
    EXPECT_FLOAT_EQ(b.pivot()->y, 5);
}

TEST(OrbitCamera, TurnToKeepsTheOrbitCenterAndDistance)
{
    resintinker::core::OrbitCamera cam;
    cam.setTarget({10, 5, 3});
    cam.setDistance(120);
    // Front: looking along +Y (the eye on -Y).
    const resintinker::core::Quat front = resintinker::core::OrbitCamera::orientationFor({0, -1, 0});
    for (float t : {0.25f, 0.5f, 1.0f}) {
        cam.turnTo(resintinker::core::slerp(cam.orientation(), front, t));
    }
    EXPECT_NEAR(cam.forward().y, 1.0f, 1e-4f);
    EXPECT_NEAR(cam.target().x, 10.0f, 1e-4f);
    EXPECT_NEAR(cam.distance(), 120.0f, 1e-3f);
    // Top: straight down with +Y up on the screen.
    cam.turnTo(resintinker::core::OrbitCamera::orientationFor({0, 0, 1}));
    EXPECT_NEAR(cam.forward().z, -1.0f, 1e-5f);
    EXPECT_NEAR(cam.up().y, 1.0f, 1e-5f);
    // With a pivot the eye turns around it.
    cam.setPivot({0, 0, 0});
    const resintinker::core::Vec3 before = cam.eye();
    const float r = resintinker::core::length(before - resintinker::core::Vec3{0, 0, 0});
    cam.turnTo(resintinker::core::OrbitCamera::orientationFor({1, 0, 0}));
    EXPECT_NEAR(resintinker::core::length(cam.eye()), r, 1e-2f);
}
