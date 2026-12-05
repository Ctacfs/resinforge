#pragma once

#include "resinforge/core/math.hpp"
#include "resinforge/core/mesh.hpp"

#include <optional>

namespace resinforge::core {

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
    OrbitCamera();

    [[nodiscard]] Vec3 target() const { return m_target; }
    [[nodiscard]] float distance() const { return m_distance; }
    [[nodiscard]] float fovY() const { return m_fovY; }
    [[nodiscard]] Quat orientation() const { return m_orientation; }

    [[nodiscard]] Vec3 right() const { return m_orientation.rotate({1, 0, 0}); }
    [[nodiscard]] Vec3 up() const { return m_orientation.rotate({0, 1, 0}); }
    [[nodiscard]] Vec3 forward() const { return m_orientation.rotate({0, 0, -1}); }
    [[nodiscard]] Vec3 eye() const { return m_target - forward() * m_distance; }

    // Looks at the target from the given direction (target -> eye), keeping world Z up.
    void setViewDirection(Vec3 towardsEye);
    void setTarget(Vec3 target) { m_target = target; }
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
    Vec3 m_target{};
    float m_distance = 300.0f;
    float m_fovY = degToRad(35.0f);
    Quat m_orientation{};
};

} // namespace resinforge::core
