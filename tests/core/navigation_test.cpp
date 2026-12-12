#include "resintinker/core/navigation.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

using namespace resintinker::core;

namespace {
constexpr float kDt = 1.0f / 60.0f;
constexpr float kDistance = 120.0f;

// The fixed mapping ResinTinker used before preferences existed (viewport prototype).
CameraDelta legacyMapping(const Axes6& in)
{
    auto shape = [](float v) {
        const float dz = 0.04f, a = std::abs(v);
        if (a <= dz) {
            return 0.0f;
        }
        const float t = std::min((a - dz) / (1.0f - dz), 1.0f);
        return std::copysign(std::pow(t, 1.6f), v);
    };
    CameraDelta d;
    const float rot = 2.4f * kDt;
    d.yaw = -shape(in.v[kAxisRy]) * rot;
    d.pitch = -shape(in.v[kAxisRx]) * rot;
    const float pan = 1.2f * kDistance * kDt;
    d.panX = -shape(in.v[kAxisTx]) * pan;
    d.panY = -shape(in.v[kAxisTy]) * pan;
    d.zoomFactor = std::exp(shape(in.v[kAxisTz]) * 2.0f * kDt);
    return d;
}

Axes6 axes(float tx, float ty, float tz, float rx, float ry, float rz)
{
    return Axes6{{tx, ty, tz, rx, ry, rz}};
}

void expectDeltaNear(const CameraDelta& a, const CameraDelta& b)
{
    EXPECT_NEAR(a.yaw, b.yaw, 1e-6f);
    EXPECT_NEAR(a.pitch, b.pitch, 1e-6f);
    EXPECT_NEAR(a.roll, b.roll, 1e-6f);
    EXPECT_NEAR(a.panX, b.panX, 1e-5f);
    EXPECT_NEAR(a.panY, b.panY, 1e-5f);
    EXPECT_NEAR(a.zoomFactor, b.zoomFactor, 1e-6f);
}
} // namespace

TEST(NavigationSettings, Defaults)
{
    const SpaceMouseSettings s;
    EXPECT_EQ(s.mode, SpaceMouseMode::Object);
    EXPECT_FALSE(s.roll);
    for (bool inv : s.invert) {
        EXPECT_FALSE(inv);
    }
    EXPECT_FLOAT_EQ(s.sensitivity, 1.0f);
    EXPECT_FLOAT_EQ(s.deadZone, 0.04f);
    const MouseSettings m;
    EXPECT_EQ(m.orbitButton, OrbitButton::Left);
    EXPECT_FALSE(m.invertWheel);
    EXPECT_TRUE(m.zoomToCursor);
    EXPECT_FLOAT_EQ(m.orbitSpeed, 1.0f);
}

TEST(NavigationSettings, ClampRangesAndNaN)
{
    SpaceMouseSettings s;
    s.sensitivity = 100.0f;
    s.translationSpeed = 0.0f;
    s.rotationSpeed = std::numeric_limits<float>::quiet_NaN();
    s.deadZone = 0.9f;
    s.clamp();
    EXPECT_FLOAT_EQ(s.sensitivity, SpaceMouseSettings::kMaxFactor);
    EXPECT_FLOAT_EQ(s.translationSpeed, SpaceMouseSettings::kMinFactor);
    EXPECT_FLOAT_EQ(s.rotationSpeed, 1.0f);
    EXPECT_FLOAT_EQ(s.deadZone, SpaceMouseSettings::kMaxDeadZone);

    MouseSettings m;
    m.orbitSpeed = -3.0f;
    m.clamp();
    EXPECT_FLOAT_EQ(m.orbitSpeed, SpaceMouseSettings::kMinFactor);
}

TEST(MapSpaceMouse, DefaultsReproduceLegacyMapping)
{
    const SpaceMouseSettings defaults;
    for (const Axes6& in : {axes(0.5f, 0, 0, 0, 0, 0), axes(0, -0.7f, 0.3f, 0, 0, 0), axes(0, 0, 0, 0.6f, -0.2f, 0.9f),
                            axes(1, 1, 1, 1, 1, 1), axes(-0.03f, 0.02f, 0, 0, 0, 0)}) {
        expectDeltaNear(mapSpaceMouse(in, defaults, kDt, kDistance), legacyMapping(in));
    }
}

TEST(MapSpaceMouse, CameraModeNegatesEveryAxis)
{
    SpaceMouseSettings object;
    SpaceMouseSettings camera;
    camera.mode = SpaceMouseMode::Camera;
    object.roll = camera.roll = true;
    const Axes6 in = axes(0.5f, -0.4f, 0.3f, 0.6f, -0.7f, 0.8f);
    const CameraDelta o = mapSpaceMouse(in, object, kDt, kDistance);
    const CameraDelta c = mapSpaceMouse(in, camera, kDt, kDistance);
    EXPECT_FLOAT_EQ(c.yaw, -o.yaw);
    EXPECT_FLOAT_EQ(c.pitch, -o.pitch);
    EXPECT_FLOAT_EQ(c.roll, -o.roll);
    EXPECT_FLOAT_EQ(c.panX, -o.panX);
    EXPECT_FLOAT_EQ(c.panY, -o.panY);
    EXPECT_NEAR(c.zoomFactor, 1.0f / o.zoomFactor, 1e-6f);
}

TEST(MapSpaceMouse, SingleAxisInversion)
{
    SpaceMouseSettings s;
    s.invert[kAxisTz] = true;
    const Axes6 in = axes(0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0);
    const CameraDelta base = mapSpaceMouse(in, SpaceMouseSettings{}, kDt, kDistance);
    const CameraDelta inv = mapSpaceMouse(in, s, kDt, kDistance);
    EXPECT_NEAR(inv.zoomFactor, 1.0f / base.zoomFactor, 1e-6f);
    EXPECT_FLOAT_EQ(inv.panX, base.panX);
    EXPECT_FLOAT_EQ(inv.panY, base.panY);
    EXPECT_FLOAT_EQ(inv.yaw, base.yaw);
    EXPECT_FLOAT_EQ(inv.pitch, base.pitch);
}

TEST(MapSpaceMouse, InversionStacksWithCameraMode)
{
    SpaceMouseSettings s;
    s.mode = SpaceMouseMode::Camera;
    s.invert[kAxisTx] = true; // double negation: same as object mode for pan X
    const Axes6 in = axes(0.5f, 0, 0, 0, 0, 0);
    EXPECT_FLOAT_EQ(mapSpaceMouse(in, s, kDt, kDistance).panX,
                    mapSpaceMouse(in, SpaceMouseSettings{}, kDt, kDistance).panX);
}

TEST(MapSpaceMouse, DeadZone)
{
    SpaceMouseSettings s;
    s.deadZone = 0.2f;
    EXPECT_TRUE(mapSpaceMouse(axes(0.19f, -0.19f, 0.1f, 0.15f, -0.2f, 0), s, kDt, kDistance).isZero());
    EXPECT_FALSE(mapSpaceMouse(axes(0.25f, 0, 0, 0, 0, 0), s, kDt, kDistance).isZero());
}

TEST(MapSpaceMouse, RollOnlyWhenEnabled)
{
    const Axes6 in = axes(0, 0, 0, 0, 0, 0.8f);
    EXPECT_TRUE(mapSpaceMouse(in, SpaceMouseSettings{}, kDt, kDistance).isZero());
    SpaceMouseSettings s;
    s.roll = true;
    EXPECT_NE(mapSpaceMouse(in, s, kDt, kDistance).roll, 0.0f);
}

TEST(MapSpaceMouse, ScalingBySensitivityAndSpeeds)
{
    const Axes6 in = axes(0.5f, 0, 0, 0, 0.5f, 0);
    const CameraDelta base = mapSpaceMouse(in, SpaceMouseSettings{}, kDt, kDistance);
    SpaceMouseSettings s;
    s.sensitivity = 2.0f;
    s.rotationSpeed = 1.5f;
    s.translationSpeed = 0.5f;
    const CameraDelta d = mapSpaceMouse(in, s, kDt, kDistance);
    EXPECT_NEAR(d.yaw, base.yaw * 3.0f, 1e-6f);
    EXPECT_NEAR(d.panX, base.panX * 1.0f, 1e-5f);
}

TEST(MouseMapping, LeftOrbitButton)
{
    const MouseSettings s;
    EXPECT_EQ(mouseActionFor(MouseButton::Left, false, s), MouseAction::Orbit);
    EXPECT_EQ(mouseActionFor(MouseButton::Left, true, s), MouseAction::Pan);
    EXPECT_EQ(mouseActionFor(MouseButton::Middle, false, s), MouseAction::Pan);
    EXPECT_EQ(mouseActionFor(MouseButton::Right, false, s), MouseAction::Pan);
    EXPECT_EQ(mouseActionFor(MouseButton::Other, false, s), MouseAction::None);
}

TEST(MouseMapping, MiddleOrbitButton)
{
    MouseSettings s;
    s.orbitButton = OrbitButton::Middle;
    EXPECT_EQ(mouseActionFor(MouseButton::Middle, false, s), MouseAction::Orbit);
    EXPECT_EQ(mouseActionFor(MouseButton::Middle, true, s), MouseAction::Pan);
    EXPECT_EQ(mouseActionFor(MouseButton::Left, false, s), MouseAction::Pan);
    EXPECT_EQ(mouseActionFor(MouseButton::Right, false, s), MouseAction::Pan);
}

TEST(MouseMapping, WheelDirectionAndOrbitSpeed)
{
    MouseSettings s;
    EXPECT_DOUBLE_EQ(wheelSteps(240.0, s), 2.0);
    s.invertWheel = true;
    EXPECT_DOUBLE_EQ(wheelSteps(240.0, s), -2.0);
    s.orbitSpeed = 2.0f;
    EXPECT_FLOAT_EQ(mouseOrbitRadiansPerPixel(s), 2.0f * nav::kOrbitRadiansPerPixel);
}

TEST(NavigationSettings, ClampCloseRange)
{
    NavigationSettings s;
    s.closeRangeMm = 500.0f;
    s.clamp();
    EXPECT_FLOAT_EQ(s.closeRangeMm, 100.0f);
    s.closeRangeMm = 0.0f;
    s.clamp();
    EXPECT_FLOAT_EQ(s.closeRangeMm, 1.0f);
    s.closeRangeMm = std::numeric_limits<float>::quiet_NaN();
    s.clamp();
    EXPECT_FLOAT_EQ(s.closeRangeMm, 15.0f);
}
