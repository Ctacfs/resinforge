#include "resintinker/core/markers.hpp"

#include <algorithm>
#include <limits>

namespace resintinker::core {

namespace {

double distanceToBounds(Vec3d p, const Boundsd& b)
{
    if (!b.valid) {
        return std::numeric_limits<double>::infinity();
    }
    const Vec3d d{std::max({b.min.x - p.x, 0.0, p.x - b.max.x}),
                  std::max({b.min.y - p.y, 0.0, p.y - b.max.y}),
                  std::max({b.min.z - p.z, 0.0, p.z - b.max.z})};
    return length(d);
}

} // namespace

AnchoredMarker anchorMarker(Vec3d world, const std::vector<AnchorFrame>& frames, std::uint64_t preferred)
{
    const AnchorFrame* best = nullptr;
    double bestDist = std::numeric_limits<double>::infinity();
    for (const AnchorFrame& f : frames) {
        if (preferred != 0 && f.object == preferred) {
            best = &f;
            break;
        }
        const double d = distanceToBounds(world, f.transform.bounds);
        if (!best || d < bestDist) {
            best = &f;
            bestDist = d;
        }
    }
    if (!best) {
        return {0, world};
    }
    return {best->object, best->transform.linear.inverse() * (world - best->transform.translation)};
}

Vec3d markerWorld(const AnchoredMarker& marker, const WorldTransform& current)
{
    return current.linear * marker.local + current.translation;
}

} // namespace resintinker::core
