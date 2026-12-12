#include "resintinker/core/gizmo.hpp"
#include "resintinker/core/placement.hpp"

#include <cmath>
#include <gtest/gtest.h>

using namespace resintinker::core;

namespace {

GizmoView makeView(Vec3 towardsEye = {-0.55f, -1.0f, 0.75f}, float distance = 300.0f)
{
    GizmoView v;
    v.camera.setViewDirection(towardsEye);
    v.camera.setTarget({0, 0, 0});
    v.camera.setDistance(distance);
    v.width = 1000.0f;
    v.height = 800.0f;
    return v;
}

Vec2f at(const GizmoView& v, Vec3 p)
{
    const auto px = v.project(p);
    EXPECT_TRUE(px.has_value());
    return px.value_or(Vec2f{});
}

Vec2f lerp(Vec2f a, Vec2f b, float t)
{
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

} // namespace

TEST(Gizmo, ProjectAndRayRoundTrip)
{
    const GizmoView v = makeView();
    const Vec3 p{10, -5, 20};
    const Vec2f px = at(v, p);
    const Ray r = v.ray(px);
    const Vec3 d = normalize(p - r.origin);
    EXPECT_NEAR(dot(d, r.direction), 1.0f, 1e-5f);
    EXPECT_NEAR(at(v, {0, 0, 0}).x, 500.0f, 1e-2f);
}

TEST(Gizmo, ConstantScreenSize)
{
    const GizmoView near = makeView({-0.55f, -1.0f, 0.75f}, 100.0f);
    const GizmoView far = makeView({-0.55f, -1.0f, 0.75f}, 400.0f);
    EXPECT_NEAR(gizmoScale(far, {}) / gizmoScale(near, {}), 4.0f, 1e-3f);
    // The projected axis has the same length in pixels.
    auto axisPx = [](const GizmoView& v) {
        const Vec2f c = at(v, {}), t = at(v, Vec3{0, 0, 1} * gizmoScale(v, {}));
        return std::hypot(t.x - c.x, t.y - c.y);
    };
    EXPECT_NEAR(axisPx(near), axisPx(far), 0.5f);
}

TEST(Gizmo, HitEachMoveHandle)
{
    const GizmoView v = makeView();
    const float s = gizmoScale(v, {});
    for (int i = 0; i < 3; ++i) {
        Vec3 a{};
        (i == 0 ? a.x : (i == 1 ? a.y : a.z)) = 1.0f;
        EXPECT_EQ(hitTest(GizmoMode::Move, v, {}, at(v, a * (s * 0.6f)), false),
                  static_cast<GizmoHandle>(static_cast<int>(GizmoHandle::AxisX) + i))
            << "axis " << i;
    }
    EXPECT_EQ(hitTest(GizmoMode::Move, v, {}, at(v, Vec3{0.35f, 0.35f, 0} * s), false), GizmoHandle::PlaneXY);
    EXPECT_EQ(hitTest(GizmoMode::Move, v, {}, at(v, Vec3{0.35f, 0, 0.35f} * s), false), GizmoHandle::PlaneXZ);
    EXPECT_EQ(hitTest(GizmoMode::Move, v, {}, {5, 5}, false), GizmoHandle::None);
    // Keep on plate: Z handles are not hit.
    EXPECT_NE(hitTest(GizmoMode::Move, v, {}, at(v, Vec3{0, 0, 0.6f} * s), true), GizmoHandle::AxisZ);
    EXPECT_NE(hitTest(GizmoMode::Move, v, {}, at(v, Vec3{0.35f, 0, 0.35f} * s), true), GizmoHandle::PlaneXZ);
}

TEST(Gizmo, HitRingsAndScale)
{
    const GizmoView v = makeView();
    const float s = gizmoScale(v, {});
    const float c45 = std::cos(0.7854f), s45 = std::sin(0.7854f);
    EXPECT_EQ(hitTest(GizmoMode::Rotate, v, {}, at(v, Vec3{c45, s45, 0} * s), false), GizmoHandle::RingZ);
    EXPECT_EQ(hitTest(GizmoMode::Rotate, v, {}, at(v, Vec3{0, c45, s45} * s), false), GizmoHandle::RingX);
    const Vec3 viewRing = (v.camera.right() * c45 + v.camera.up() * s45) * (s * 1.2f);
    EXPECT_EQ(hitTest(GizmoMode::Rotate, v, {}, at(v, viewRing), false), GizmoHandle::RingView);
    EXPECT_EQ(hitTest(GizmoMode::Scale, v, {}, at(v, {}), false), GizmoHandle::Uniform);
    EXPECT_EQ(hitTest(GizmoMode::Scale, v, {}, at(v, Vec3{0, 0, s}), false), GizmoHandle::AxisZ);
    EXPECT_FALSE(buildGizmo(GizmoMode::Rotate, v, {}, GizmoHandle::RingX, false).empty());
    EXPECT_TRUE(buildGizmo(GizmoMode::None, v, {}, GizmoHandle::None, false).empty());
}

TEST(Gizmo, AxisDragFollowsCursor)
{
    const GizmoView v = makeView();
    // Dragging from the projection of x=10 to the projection of x=30 on the X axis moves by 20.
    const auto d = axisDragDistance(v, {}, {1, 0, 0}, at(v, {10, 0, 0}), at(v, {30, 0, 0}));
    ASSERT_TRUE(d.has_value());
    EXPECT_NEAR(*d, 20.0f, 1e-2f);
    // Axis seen end-on: undefined.
    const GizmoView top = makeView({0, 0, 1});
    EXPECT_FALSE(axisDragDistance(top, {}, {0, 0, 1}, {500, 400}, {520, 400}).has_value());
}

TEST(Gizmo, PlaneDrag)
{
    const GizmoView v = makeView();
    const auto d = planeDragDelta(v, {}, {0, 0, 1}, at(v, {5, 5, 0}), at(v, {25, -10, 0}));
    ASSERT_TRUE(d.has_value());
    EXPECT_NEAR(d->x, 20.0f, 1e-2f);
    EXPECT_NEAR(d->y, -15.0f, 1e-2f);
    EXPECT_NEAR(d->z, 0.0f, 1e-3f);
}

TEST(Gizmo, RingAngleInPlaneAndEdgeOn)
{
    const GizmoView v = makeView();
    // Quarter turn counter-clockwise about +Z (seen from above): +90 degrees.
    const float a = ringDragAngle(v, {}, {0, 0, 1}, at(v, {20, 0, 0}), at(v, {0, 20, 0}));
    EXPECT_NEAR(a, kPi / 2, 1e-3f);
    // Edge-on: looking along -Y at a ring around Y... use the X ring seen from the side (+X towards eye):
    // the ring plane (YZ) faces the viewer, so take the Z ring seen exactly from the side instead.
    const GizmoView side = makeView({0, -1, 0});
    const Vec2f c = at(side, {});
    // Screen angle fallback: moving from right of center to above center = counter-clockwise on screen.
    const float e = ringDragAngle(side, {}, {0, 0, 1}, {c.x + 50, c.y}, {c.x, c.y - 50});
    EXPECT_NEAR(std::abs(e), kPi / 2, 1e-3f);
}

TEST(Gizmo, ScaleRatios)
{
    const GizmoView v = makeView();
    const float s = gizmoScale(v, {});
    const Vec2f c = at(v, {});
    const Vec2f tip = at(v, Vec3{0, 0, s});
    EXPECT_NEAR(axisScaleRatio(v, {}, {0, 0, 1}, tip, lerp(c, tip, 2.0f)), 2.0f, 1e-3f);
    EXPECT_NEAR(uniformScaleRatio(v, {}, {c.x + 40, c.y}, {c.x, c.y + 20}), 0.5f, 1e-4f);
    EXPECT_GE(uniformScaleRatio(v, {}, {c.x + 40, c.y}, c), 0.01f);
}

TEST(Gizmo, UnwrapAndSnap)
{
    AngleUnwrapper u;
    u.update(3.0f);
    EXPECT_NEAR(u.update(-3.0f), 3.0f + (2 * kPi - 6.0f), 1e-4f); // crossed +pi, kept increasing
    EXPECT_FLOAT_EQ(snapTo(17.4f, 5.0f), 15.0f);
    EXPECT_FLOAT_EQ(snapTo(17.6f, 5.0f), 20.0f);
    EXPECT_FLOAT_EQ(snapTo(17.6f, 0.0f), 17.6f);
}

TEST(Placement, RotateAboutWorldAxisMatchesPlateAxis)
{
    Placement a, b;
    a.rotationDeg = {10, 20, 30};
    b = a;
    a.rotateAboutPlateAxis(2, 45);
    b.rotateAboutWorldAxis({0, 0, 3}, 45);
    for (int i = 0; i < 3; ++i) {
        EXPECT_NEAR(a.rotationDeg[i], b.rotationDeg[i], 1e-9);
    }
}

#include "resintinker/core/history.hpp"

TEST(History, GestureMergesAcrossPauses)
{
    using namespace std::chrono_literals;
    History<int> h(0);
    const auto t0 = History<int>::Clock::now();
    h.push(1, "g", t0, true);
    h.push(2, "g", t0 + 5s, true); // long pause: still one step
    h.push(3, "g", t0 + 9s, true);
    h.endGesture("g");
    h.push(4, "g", t0 + 9500ms, true); // a new gesture with the same key after endGesture: new step
    h.endGesture("g");
    EXPECT_TRUE(h.undo());
    EXPECT_EQ(h.current(), 3);
    EXPECT_TRUE(h.undo());
    EXPECT_EQ(h.current(), 0);
    EXPECT_FALSE(h.canUndo());
}

TEST(History, CancelAndNoOpGesture)
{
    History<int> h(0);
    h.push(5);
    h.push(6, "g", History<int>::Clock::now(), true);
    h.push(7, "g", History<int>::Clock::now(), true);
    EXPECT_TRUE(h.cancelGesture("g"));
    EXPECT_EQ(h.current(), 5);
    EXPECT_FALSE(h.canRedo());
    EXPECT_TRUE(h.undo());
    EXPECT_EQ(h.current(), 0);
    // A gesture that ends where it started leaves no step.
    History<int> n(0);
    n.push(1, "g", History<int>::Clock::now(), true);
    n.push(0 + 2, "g", History<int>::Clock::now(), true);
    n.push(0, "g", History<int>::Clock::now(), true);
    n.endGesture("g");
    EXPECT_FALSE(n.canUndo());
    EXPECT_FALSE(n.cancelGesture("g"));
}

TEST(History, CancelAfterUndoRedo)
{
    History<int> h(0);
    const auto now = History<int>::Clock::now();
    h.push(10, "g1", now, true);
    h.push(20, "g1", now, true);
    h.endGesture("g1");
    h.undo();
    h.redo();
    h.push(35, "g2", now, true);
    EXPECT_TRUE(h.cancelGesture("g2"));
    EXPECT_EQ(h.current(), 20);
}

TEST(Mat3d, Inverse)
{
    const Mat3d a = Mat3d::scale({2, 3, 0.5}) * Mat3d::rotationAbout({1, 2, 3}, 0.7);
    const Mat3d i = a * a.inverse();
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            EXPECT_NEAR(i.m[r][c], r == c ? 1.0 : 0.0, 1e-12);
        }
    }
}
