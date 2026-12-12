#pragma once

// Transform gizmo: geometry, screen-space hit testing and drag math. No Qt dependency.
// All positions are world space (mm); cursor positions are viewport pixels (origin top-left, y down).

#include "resintinker/core/camera.hpp"
#include "resintinker/core/math.hpp"

#include <optional>
#include <vector>

namespace resintinker::core {

enum class GizmoMode { None, Move, Rotate, Scale };

enum class GizmoHandle {
    None,
    AxisX,
    AxisY,
    AxisZ,
    PlaneXY,
    PlaneXZ,
    PlaneYZ,
    RingX,
    RingY,
    RingZ,
    RingView,
    Uniform,
    Body, // the model itself (move gizmo only; detected by the caller with a pick)
};

struct Vec2f
{
    float x = 0.0f;
    float y = 0.0f;
};

// Camera plus viewport size: projection to and rays from pixels.
struct GizmoView
{
    OrbitCamera camera;
    float width = 1.0f;
    float height = 1.0f;

    [[nodiscard]] float aspect() const { return width / (height > 0.0f ? height : 1.0f); }
    // Pixel position of a world point; nullopt when it is behind the camera.
    [[nodiscard]] std::optional<Vec2f> project(Vec3 p) const;
    [[nodiscard]] Ray ray(Vec2f px) const;
    // World units per pixel at the depth of p.
    [[nodiscard]] float worldPerPixel(Vec3 p) const;
};

inline constexpr float kGizmoSizePx = 110.0f; // axis length / ring radius on screen
inline constexpr float kGizmoHitPx = 7.0f;

// World size of the gizmo at `center` for a constant on-screen size.
float gizmoScale(const GizmoView& view, Vec3 center);

// Axis index (0..2) of an axis / plane-normal / ring handle; -1 otherwise.
int handleAxis(GizmoHandle h);

struct GizmoVertex
{
    float x, y, z;
    float r, g, b;
};

// Triangles (screen-facing thick lines, arrow heads, cubes, plane squares).
std::vector<GizmoVertex> buildGizmo(GizmoMode mode, const GizmoView& view, Vec3 center, GizmoHandle highlight,
                                    bool zLocked);

// Handle under the cursor (screen space). zLocked: move along Z unavailable (keep on plate).
GizmoHandle hitTest(GizmoMode mode, const GizmoView& view, Vec3 center, Vec2f cursor, bool zLocked);

// ---- Drag math -------------------------------------------------------------------------------

// Movement along `axis` (unit) through `origin` between two cursor positions; nullopt if undefined
// (axis seen end-on).
std::optional<float> axisDragDistance(const GizmoView& view, Vec3 origin, Vec3 axis, Vec2f start, Vec2f now);
// Movement in the plane through `origin` with normal `normal`; nullopt if the plane is edge-on / behind.
std::optional<Vec3> planeDragDelta(const GizmoView& view, Vec3 origin, Vec3 normal, Vec2f start, Vec2f now);
// Signed angle (radians, right-handed about `axis`) swept by the cursor around `center`, in (-pi, pi].
// Uses the ring plane, or the screen when the plane is nearly edge-on.
float ringDragAngle(const GizmoView& view, Vec3 center, Vec3 axis, Vec2f start, Vec2f now);
// Scale ratio along `axis` (cursor distance from the center along the projected axis), >= 0.01.
float axisScaleRatio(const GizmoView& view, Vec3 center, Vec3 axis, Vec2f start, Vec2f now);
// Uniform scale ratio (screen distances from the projected center), >= 0.01.
float uniformScaleRatio(const GizmoView& view, Vec3 center, Vec2f start, Vec2f now);

// Unwraps a sequence of angles in (-pi, pi] into a continuous total.
class AngleUnwrapper
{
public:
    float update(float raw);
    [[nodiscard]] float total() const { return m_total; }

private:
    float m_last = 0.0f;
    float m_total = 0.0f;
};

float snapTo(float value, float step);

} // namespace resintinker::core
