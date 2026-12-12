#pragma once

#include "resintinker/core/math.hpp"
#include "resintinker/core/mesh.hpp"

#include <optional>

namespace resintinker::core {

struct Ray
{
    Vec3 origin;
    Vec3 direction; // normalized
};

// Intersection of a ray with the plane Z = planeZ (only in front of the origin).
std::optional<Vec3> intersectPlaneZ(const Ray& ray, float planeZ = 0.0f);

// Orbit camera in a Z-up world. The camera looks at `target` from `distance`;
// `orientation` maps camera-local axes (right = +X, up = +Y, back = +Z) to world space.
class OrbitCamera
{
public:
    // Everything needed to restore a view (project files).
    struct State
    {
        Vec3 target;
        float distance = 0;
        Quat orientation;
        std::optional<Vec3> pivot;
    };
    [[nodiscard]] State state() const { return {m_target, m_distance, m_orientation, m_pivot}; }
    void setState(const State& s)
    {
        m_target = s.target;
        m_distance = s.distance;
        m_orientation = s.orientation;
        m_pivot = s.pivot;
    }

    OrbitCamera();

    [[nodiscard]] Vec3 target() const { return m_target; }
    [[nodiscard]] float distance() const { return m_distance; }
    [[nodiscard]] float fovY() const { return m_fovY; }
    // Close-range floor (mm): zoom and pan speed are computed from at least this distance, and zooming in
    // closer than it pushes the target forward ("dolly through").
    void setCloseRange(float mm) { m_closeRange = mm; }
    [[nodiscard]] float closeRange() const { return m_closeRange; }
    [[nodiscard]] float speedDistance() const
    {
        return m_distance > m_closeRange ? m_distance : m_closeRange;
    }
    [[nodiscard]] Quat orientation() const { return m_orientation; }

    [[nodiscard]] Vec3 right() const { return m_orientation.rotate({1, 0, 0}); }
    [[nodiscard]] Vec3 up() const { return m_orientation.rotate({0, 1, 0}); }
    [[nodiscard]] Vec3 forward() const { return m_orientation.rotate({0, 0, -1}); }
    [[nodiscard]] Vec3 eye() const { return m_target - forward() * m_distance; }

    // Orbit center set by the user (e.g. double-click on the surface). It may lie off the view axis:
    // rotation then turns the camera around it, zoom moves towards it, and the target is kept on the view
    // axis at the pivot's depth. setPivot() does not move the camera. Cleared by setTarget(),
    // setViewDirection(), fit(), and when the camera passes the pivot.
    void setPivot(Vec3 point);
    void clearPivot() { m_pivot.reset(); }
    [[nodiscard]] const std::optional<Vec3>& pivot() const { return m_pivot; }
    // The point rotation turns around: the pivot if set, otherwise the target.
    [[nodiscard]] Vec3 orbitCenter() const { return m_pivot ? *m_pivot : m_target; }

    // Looks at the target from the given direction (target -> eye), keeping world Z up.
    void setViewDirection(Vec3 towardsEye);
    // Orientation looking from `towardsEye` with world Z up (straight down: +Y up on the screen).
    [[nodiscard]] static Quat orientationFor(Vec3 towardsEye);
    // Turns the camera to `q` around the orbit center (pivot or target), keeping the distance (view cube).
    void turnTo(const Quat& q) { applyOrientation(q.normalized()); }
    void setTarget(Vec3 target)
    {
        m_target = target;
        m_pivot.reset();
    }
    void setDistance(float d);

    // Turntable orbit: yaw around world Z, pitch around the camera's right axis. Pitch never tips the
    // camera over a pole, but an upside-down camera can always pitch back towards upright.
    void orbit(float yawRadians, float pitchRadians);
    // Rotation around the camera's own axes (used by 6-DoF input), pivoting around the target.
    void rotateLocal(float pitchRadians, float yawRadians, float rollRadians);
    // Moves the target in the view plane, in world units.
    void pan(float dxWorld, float dyWorld);
    // Moves towards the target; factor < 1 zooms in. Close to the target the target itself is pushed
    // forward, so zooming in never stalls.
    void dolly(float factor);
    // Scales the camera position about `point` so that `point` keeps its screen position.
    void zoomTowards(Vec3 point, float factor);
    // Frames the bounding sphere of `box` for the given viewport aspect (width / height).
    void fit(const Aabb& box, float aspect);

    // World units per pixel at the target depth, for a viewport of the given height in pixels.
    [[nodiscard]] float worldPerPixelAtTarget(float viewportHeightPx) const;
    // Ray through normalized device coordinates (x, y in [-1, 1], y up).
    [[nodiscard]] Ray rayThroughNdc(float ndcX, float ndcY, float aspect) const;
    // Near/far planes covering `scene`, with a sane minimum near distance.
    [[nodiscard]] std::pair<float, float> clipPlanes(const Aabb& scene) const;

private:
    // Applies a new orientation, turning the eye around the pivot (if any).
    void applyOrientation(const Quat& next);
    // Keeps the eye, puts the target on the view axis at the pivot's depth; drops a pivot behind the eye.
    void syncTargetToPivot();

    Vec3 m_target{};
    float m_distance = 300.0f;
    float m_closeRange = 15.0f;
    std::optional<Vec3> m_pivot;
    float m_fovY = degToRad(35.0f);
    Quat m_orientation{};
};

} // namespace resintinker::core
