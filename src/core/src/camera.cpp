#include "resinforge/core/camera.hpp"

#include <algorithm>
#include <cmath>

namespace resinforge::core {
namespace {
constexpr Vec3 kWorldUp{0, 0, 1};
constexpr float kMinDistance = 0.5f;   // mm
constexpr float kMaxDistance = 50000.f; // mm
// Below this distance, zooming in moves the target forward instead of shrinking the distance further
// ("dolly through"), so zoom never stalls and pan speed (proportional to distance) stays usable.
constexpr float kDollyThroughDistance = 5.0f; // mm
} // namespace

std::optional<Vec3> intersectPlaneZ(const Ray& ray, float planeZ)
{
    if (std::abs(ray.direction.z) < 1e-6f) {
        return std::nullopt;
    }
    const float t = (planeZ - ray.origin.z) / ray.direction.z;
    if (t <= 0.0f) {
        return std::nullopt;
    }
    return ray.origin + ray.direction * t;
}

OrbitCamera::OrbitCamera()
{
    setViewDirection({-0.55f, -1.0f, 0.75f});
}

void OrbitCamera::setViewDirection(Vec3 towardsEye)
{
    const Vec3 back = normalize(towardsEye);
    Vec3 right = cross(kWorldUp, back);
    if (length(right) < 1e-5f) {
        right = {1, 0, 0}; // looking straight down/up
    }
    right = normalize(right);
    const Vec3 up = cross(back, right);
    m_orientation = Quat::fromBasis(right, up, back);
}

void OrbitCamera::setDistance(float d)
{
    m_distance = std::clamp(d, kMinDistance, kMaxDistance);
}

void OrbitCamera::orbit(float yawRadians, float pitchRadians)
{
    const Quat yaw = Quat::fromAxisAngle(kWorldUp, yawRadians);
    const Quat pitch = Quat::fromAxisAngle(right(), pitchRadians);
    const Quat candidate = (yaw * pitch * m_orientation).normalized();
    // Do not tip over the poles: a turntable camera keeps its up vector above the horizon. A camera
    // that is already upside down (after free 6-DoF rotation) may always pitch back towards upright.
    const float upZ = candidate.rotate({0, 1, 0}).z;
    if (upZ > 0.01f || upZ > up().z) {
        m_orientation = candidate;
    } else {
        m_orientation = (yaw * m_orientation).normalized();
    }
}

void OrbitCamera::rotateLocal(float pitchRadians, float yawRadians, float rollRadians)
{
    const Quat local = Quat::fromAxisAngle({1, 0, 0}, pitchRadians) * Quat::fromAxisAngle({0, 1, 0}, yawRadians) *
                       Quat::fromAxisAngle({0, 0, 1}, rollRadians);
    m_orientation = (m_orientation * local).normalized();
}

void OrbitCamera::pan(float dxWorld, float dyWorld)
{
    m_target += right() * dxWorld + up() * dyWorld;
}

void OrbitCamera::dolly(float factor)
{
    if (factor < 1.0f) {
        const float wanted = m_distance * factor;
        if (wanted < kDollyThroughDistance) {
            // Move the eye forward by a step that never shrinks below the one at the threshold.
            const float step = std::max(m_distance, kDollyThroughDistance) * (1.0f - factor);
            const float keep = std::max(wanted, std::min(m_distance, kDollyThroughDistance));
            const float eyeAdvance = step;
            const float distanceLoss = m_distance - keep;
            m_target += forward() * (eyeAdvance - distanceLoss);
            m_distance = keep;
            return;
        }
    }
    setDistance(m_distance * factor);
}

void OrbitCamera::zoomTowards(Vec3 point, float factor)
{
    const float newDistance = std::clamp(m_distance * factor, kMinDistance, kMaxDistance);
    const float f = newDistance / m_distance;
    // Homothety about `point`: eye and target move along their lines to `point`,
    // so the ray from the eye through `point` keeps its direction.
    m_target = point + (m_target - point) * f;
    m_distance = newDistance;
}

void OrbitCamera::fit(const Aabb& box, float aspect)
{
    if (!box.valid) {
        return;
    }
    const float radius = std::max(box.radius(), 1.0f);
    const float halfFovY = m_fovY * 0.5f;
    const float halfFovX = std::atan(std::tan(halfFovY) * std::max(aspect, 1e-3f));
    const float halfFov = std::min(halfFovY, halfFovX);
    m_target = box.center();
    setDistance(radius / std::sin(halfFov) * 1.05f);
}

float OrbitCamera::worldPerPixelAtTarget(float viewportHeightPx) const
{
    return 2.0f * m_distance * std::tan(m_fovY * 0.5f) / std::max(viewportHeightPx, 1.0f);
}

Ray OrbitCamera::rayThroughNdc(float ndcX, float ndcY, float aspect) const
{
    const float t = std::tan(m_fovY * 0.5f);
    const Vec3 dir = forward() + right() * (ndcX * t * aspect) + up() * (ndcY * t);
    return {eye(), normalize(dir)};
}

std::pair<float, float> OrbitCamera::clipPlanes(const Aabb& scene) const
{
    if (!scene.valid) {
        return {1.0f, 10000.0f};
    }
    const float r = std::max(scene.radius(), 1.0f);
    const float d = dot(scene.center() - eye(), forward());
    const float farPlane = std::max(d + r, 1.0f) * 1.01f;
    const float nearPlane = std::max({d - r, farPlane * 1e-4f, 0.05f});
    return {nearPlane, farPlane};
}

} // namespace resinforge::core
