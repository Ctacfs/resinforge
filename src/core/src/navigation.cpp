#include "resintinker/core/navigation.hpp"

#include <algorithm>
#include <cmath>

namespace resintinker::core {
namespace {
float clampFactor(float v, float lo, float hi, float fallback)
{
    return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
}
} // namespace

void SpaceMouseSettings::clamp()
{
    const SpaceMouseSettings d;
    sensitivity = clampFactor(sensitivity, kMinFactor, kMaxFactor, d.sensitivity);
    translationSpeed = clampFactor(translationSpeed, kMinFactor, kMaxFactor, d.translationSpeed);
    rotationSpeed = clampFactor(rotationSpeed, kMinFactor, kMaxFactor, d.rotationSpeed);
    deadZone = clampFactor(deadZone, 0.0f, kMaxDeadZone, d.deadZone);
}

void NavigationSettings::clamp()
{
    closeRangeMm = clampFactor(closeRangeMm, kMinCloseRange, kMaxCloseRange, NavigationSettings{}.closeRangeMm);
}

void MouseSettings::clamp()
{
    orbitSpeed = clampFactor(orbitSpeed, SpaceMouseSettings::kMinFactor, SpaceMouseSettings::kMaxFactor,
                             MouseSettings{}.orbitSpeed);
}

float shapeAxis(float value, float deadZone)
{
    const float a = std::abs(value);
    if (a <= deadZone || deadZone >= 1.0f) {
        return 0.0f;
    }
    const float t = std::min((a - deadZone) / (1.0f - deadZone), 1.0f);
    return std::copysign(std::pow(t, nav::kResponseCurve), value);
}

CameraDelta mapSpaceMouse(const Axes6& input, const SpaceMouseSettings& s, float dt, float cameraDistance)
{
    std::array<float, kAxisCount> a{};
    for (std::size_t i = 0; i < kAxisCount; ++i) {
        float v = shapeAxis(input.v[i], s.deadZone);
        if (s.mode == SpaceMouseMode::Camera) {
            v = -v;
        }
        if (s.invert[i]) {
            v = -v;
        }
        a[i] = v;
    }

    CameraDelta d;
    // Object mode: the model follows the cap, so the camera moves the opposite way.
    const float rot = nav::kRotateRadPerSec * s.sensitivity * s.rotationSpeed * dt;
    d.yaw = -a[kAxisRy] * rot;
    d.pitch = -a[kAxisRx] * rot;
    d.roll = s.roll ? -a[kAxisRz] * rot * nav::kRollFactor : 0.0f;

    const float translation = s.sensitivity * s.translationSpeed;
    const float pan = nav::kPanDistancePerSec * translation * cameraDistance * dt;
    d.panX = -a[kAxisTx] * pan;
    d.panY = -a[kAxisTy] * pan;
    d.zoomFactor = a[kAxisTz] == 0.0f ? 1.0f : std::exp(a[kAxisTz] * nav::kZoomPerSec * translation * dt);

    // Normalize negative zeros so isZero() is reliable.
    for (float* f : {&d.yaw, &d.pitch, &d.roll, &d.panX, &d.panY}) {
        if (*f == 0.0f) {
            *f = 0.0f;
        }
    }
    return d;
}

MouseAction mouseActionFor(MouseButton button, bool shift, const MouseSettings& s)
{
    const MouseButton orbitButton = s.orbitButton == OrbitButton::Left ? MouseButton::Left : MouseButton::Middle;
    switch (button) {
    case MouseButton::Left:
    case MouseButton::Middle:
        if (button == orbitButton) {
            return shift ? MouseAction::Pan : MouseAction::Orbit;
        }
        return MouseAction::Pan;
    case MouseButton::Right:
        return MouseAction::Pan;
    case MouseButton::Other:
        break;
    }
    return MouseAction::None;
}

} // namespace resintinker::core
