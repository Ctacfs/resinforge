#pragma once

// Navigation settings and the pure input -> camera-motion mapping (no Qt, unit-tested).

#include <array>
#include <cstddef>

namespace resintinker::core {

enum class SpaceMouseMode
{
    Object, // the scene follows the cap
    Camera, // the cap moves the camera (every axis acts the opposite way)
};

// Axis order used everywhere: tx (pan X), ty (pan Y), tz (zoom), rx (tilt), ry (twist), rz (roll).
enum SpaceMouseAxis : std::size_t { kAxisTx = 0, kAxisTy, kAxisTz, kAxisRx, kAxisRy, kAxisRz, kAxisCount };

struct SpaceMouseSettings
{
    static constexpr float kMinFactor = 0.1f;
    static constexpr float kMaxFactor = 5.0f;
    static constexpr float kMaxDeadZone = 0.5f;

    SpaceMouseMode mode = SpaceMouseMode::Object;
    bool roll = false;
    std::array<bool, kAxisCount> invert{};
    float sensitivity = 1.0f;
    float translationSpeed = 1.0f;
    float rotationSpeed = 1.0f;
    float deadZone = 0.04f;

    // Brings every value into its valid range (NaN -> default).
    void clamp();
    bool operator==(const SpaceMouseSettings&) const = default;
};

enum class OrbitButton { Left, Middle };

// Shared by mouse and SpaceMouse navigation.
struct NavigationSettings
{
    static constexpr float kMinCloseRange = 1.0f;   // mm
    static constexpr float kMaxCloseRange = 100.0f; // mm

    bool doubleClickPivot = true;
    bool showPivot = true;
    float closeRangeMm = 15.0f;

    void clamp();
    bool operator==(const NavigationSettings&) const = default;
};

struct MouseSettings
{
    OrbitButton orbitButton = OrbitButton::Left;
    bool invertWheel = false;
    bool zoomToCursor = true;
    float orbitSpeed = 1.0f;

    void clamp();
    bool operator==(const MouseSettings&) const = default;
};

// Normalized six-axis input, each in [-1, 1].
struct Axes6
{
    std::array<float, kAxisCount> v{};
};

// Camera motion for one frame.
struct CameraDelta
{
    float yaw = 0.0f;   // radians, around world Z
    float pitch = 0.0f; // radians, around the camera's right axis
    float roll = 0.0f;  // radians, around the viewing direction
    float panX = 0.0f;  // world units along the camera's right axis
    float panY = 0.0f;  // world units along the camera's up axis
    float zoomFactor = 1.0f; // camera distance multiplier (< 1 zooms in)

    [[nodiscard]] bool isZero() const
    {
        return yaw == 0.0f && pitch == 0.0f && roll == 0.0f && panX == 0.0f && panY == 0.0f && zoomFactor == 1.0f;
    }
};

// Tuning constants shared by the mapping and the legacy-compatibility tests.
namespace nav {
constexpr float kResponseCurve = 1.6f;        // > 1 gives finer control near the center
constexpr float kRotateRadPerSec = 2.4f;      // SpaceMouse, at full deflection
constexpr float kPanDistancePerSec = 1.2f;    // SpaceMouse, fraction of camera distance per second
constexpr float kZoomPerSec = 2.0f;           // SpaceMouse, exponential zoom rate
constexpr float kRollFactor = 0.5f;           // roll is slower than tilt/twist
constexpr float kOrbitRadiansPerPixel = 0.0075f; // mouse
constexpr double kZoomPerWheelStep = 0.85;    // mouse
} // namespace nav

// Dead zone + response curve for one axis.
float shapeAxis(float value, float deadZone);

// Maps SpaceMouse input to camera motion for a frame of `dt` seconds.
CameraDelta mapSpaceMouse(const Axes6& input, const SpaceMouseSettings& settings, float dt, float cameraDistance);

enum class MouseButton { Left, Middle, Right, Other };
enum class MouseAction { None, Orbit, Pan };

// What a drag with `button` does (Shift turns the orbit button into pan).
MouseAction mouseActionFor(MouseButton button, bool shift, const MouseSettings& settings);

// Orbit angle per pixel of mouse movement.
inline float mouseOrbitRadiansPerPixel(const MouseSettings& s) { return nav::kOrbitRadiansPerPixel * s.orbitSpeed; }

// Signed wheel steps after applying the direction setting (positive zooms in).
inline double wheelSteps(double angleDeltaY, const MouseSettings& s)
{
    const double steps = angleDeltaY / 120.0;
    return s.invertWheel ? -steps : steps;
}

} // namespace resintinker::core
