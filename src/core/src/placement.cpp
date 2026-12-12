#include "resintinker/core/placement.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <thread>
#include <vector>

namespace resintinker::core {

double unitFactor(ModelUnit unit)
{
    switch (unit) {
    case ModelUnit::Centimeter:
        return 10.0;
    case ModelUnit::Inch:
        return 25.4;
    case ModelUnit::Millimeter:
        break;
    }
    return 1.0;
}

void ProjectSettings::clamp()
{
    autosaveMinutes = std::clamp(autosaveMinutes, kMinMinutes, kMaxMinutes);
}

void ModelSettings::clamp()
{
    if (!std::isfinite(arrangeSpacing)) {
        arrangeSpacing = 5.0;
    }
    arrangeSpacing = std::clamp(arrangeSpacing, 0.0, kMaxSpacing);
}

bool Placement::hasDelta() const
{
    return rotationDeg != Vec3d{} || scale != Vec3d{1.0, 1.0, 1.0};
}

void Placement::apply()
{
    base = Mat3d::scale(scale) * rotationFromEuler(rotationDeg) * base;
    rotationDeg = {};
    scale = {1.0, 1.0, 1.0};
}

void Placement::reset()
{
    rotationDeg = {};
    scale = {1.0, 1.0, 1.0};
}

void Placement::rotateAboutPlateAxis(int axis, double degrees)
{
    const Mat3d r = Mat3d::rotation(axis, degToRadD(degrees)) * rotationFromEuler(rotationDeg);
    rotationDeg = eulerFromRotation(r);
}

void Placement::rotateAboutWorldAxis(Vec3d axis, double degrees)
{
    const Mat3d r = Mat3d::rotationAbout(axis, degToRadD(degrees)) * rotationFromEuler(rotationDeg);
    rotationDeg = eulerFromRotation(r);
}

void Placement::clamp()
{
    for (int i = 0; i < 3; ++i) {
        double& s = scale[i];
        if (!std::isfinite(s)) {
            s = 1.0;
        }
        s = std::clamp(s, kMinScale, kMaxScale);
    }
    if (!std::isfinite(elevation) || elevation < 0.0) {
        elevation = 0.0;
    }
    for (int i = 0; i < 3; ++i) {
        rotationDeg[i] = std::isfinite(rotationDeg[i]) ? normalizeDegrees(rotationDeg[i]) : 0.0;
    }
    if (!std::isfinite(position.x)) {
        position.x = 0.0;
    }
    if (!std::isfinite(position.y)) {
        position.y = 0.0;
    }
}

double normalizeDegrees(double deg)
{
    double d = std::fmod(deg, 360.0);
    if (d <= -180.0) {
        d += 360.0;
    } else if (d > 180.0) {
        d -= 360.0;
    }
    const double rounded = std::round(d);
    if (std::abs(d - rounded) < 1e-9) {
        d = rounded;
    }
    if (d == -180.0) {
        d = 180.0;
    }
    return d == 0.0 ? 0.0 : d; // no negative zero
}

Mat3d rotationFromEuler(Vec3d degrees)
{
    return Mat3d::rotation(2, degToRadD(degrees.z)) * Mat3d::rotation(1, degToRadD(degrees.y)) *
           Mat3d::rotation(0, degToRadD(degrees.x));
}

Vec3d eulerFromRotation(const Mat3d& r)
{
    // R = Rz(c) Ry(b) Rx(a): R20 = -sin b, R21 = cos b sin a, R22 = cos b cos a,
    //                        R10 = sin c cos b, R00 = cos c cos b.
    const double sb = std::clamp(-r.m[2][0], -1.0, 1.0);
    double a = 0.0;
    double b = 0.0;
    double c = 0.0;
    if (std::abs(sb) > 1.0 - 1e-12) {
        b = sb > 0 ? kPiD / 2 : -kPiD / 2;
        a = 0.0;
        c = std::atan2(-r.m[0][1], r.m[1][1]);
    } else {
        b = std::asin(sb);
        a = std::atan2(r.m[2][1], r.m[2][2]);
        c = std::atan2(r.m[1][0], r.m[0][0]);
    }
    return {normalizeDegrees(radToDegD(a)), normalizeDegrees(radToDegD(b)), normalizeDegrees(radToDegD(c))};
}

Mat3d linearPart(const Placement& p)
{
    return Mat3d::scale(p.scale) * rotationFromEuler(p.rotationDeg) * p.base *
           Mat3d::uniform(unitFactor(p.unit));
}

namespace {

Boundsd boundsRange(const float* pos, std::size_t vertexBegin, std::size_t vertexEnd, const Mat3d& l)
{
    constexpr double inf = std::numeric_limits<double>::infinity();
    double mnx = inf, mny = inf, mnz = inf, mxx = -inf, mxy = -inf, mxz = -inf;
    const auto& m = l.m;
    for (std::size_t v = vertexBegin; v < vertexEnd; ++v) {
        const double x = pos[v * 3], y = pos[v * 3 + 1], z = pos[v * 3 + 2];
        const double wx = m[0][0] * x + m[0][1] * y + m[0][2] * z;
        const double wy = m[1][0] * x + m[1][1] * y + m[1][2] * z;
        const double wz = m[2][0] * x + m[2][1] * y + m[2][2] * z;
        mnx = std::min(mnx, wx);
        mxx = std::max(mxx, wx);
        mny = std::min(mny, wy);
        mxy = std::max(mxy, wy);
        mnz = std::min(mnz, wz);
        mxz = std::max(mxz, wz);
    }
    Boundsd b;
    b.valid = vertexEnd > vertexBegin;
    b.min = {mnx, mny, mnz};
    b.max = {mxx, mxy, mxz};
    return b;
}

void merge(Boundsd& into, const Boundsd& b)
{
    if (!b.valid) {
        return;
    }
    if (!into.valid) {
        into = b;
        return;
    }
    for (int i = 0; i < 3; ++i) {
        into.min[i] = std::min(into.min[i], b.min[i]);
        into.max[i] = std::max(into.max[i], b.max[i]);
    }
}

} // namespace

Boundsd transformedBounds(std::span<const float> positions, const Mat3d& linear)
{
    const std::size_t vertices = positions.size() / 3;
    constexpr std::size_t kParallelThreshold = 200'000;
    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    if (vertices < kParallelThreshold || hw == 1) {
        return boundsRange(positions.data(), 0, vertices, linear);
    }
    const std::size_t chunks = std::min<std::size_t>(hw, vertices / (kParallelThreshold / 4));
    std::vector<Boundsd> partial(chunks);
    {
        std::vector<std::thread> threads;
        threads.reserve(chunks - 1);
        const std::size_t per = (vertices + chunks - 1) / chunks;
        for (std::size_t c = 1; c < chunks; ++c) {
            const std::size_t begin = c * per;
            const std::size_t end = std::min(vertices, begin + per);
            threads.emplace_back(
                [&, c, begin, end] { partial[c] = boundsRange(positions.data(), begin, end, linear); });
        }
        partial[0] = boundsRange(positions.data(), 0, std::min(vertices, per), linear);
        for (auto& t : threads) {
            t.join();
        }
    }
    Boundsd result;
    for (const auto& b : partial) {
        merge(result, b);
    }
    return result;
}

WorldTransform solvePlacement(const Placement& p, const Boundsd& linearBounds)
{
    WorldTransform w;
    w.linear = linearPart(p);
    if (!linearBounds.valid) {
        w.translation = {p.position.x, p.position.y, p.effectiveElevation()};
        return w;
    }
    const Vec3d c = linearBounds.center();
    w.translation = {p.position.x - c.x, p.position.y - c.y, p.effectiveElevation() - linearBounds.min.z};
    w.bounds = linearBounds;
    w.bounds.min = linearBounds.min + w.translation;
    w.bounds.max = linearBounds.max + w.translation;
    return w;
}

WorldTransform solvePlacement(const Placement& p, std::span<const float> positions)
{
    return solvePlacement(p, transformedBounds(positions, linearPart(p)));
}

unsigned volumeViolations(const Boundsd& world, const BuildVolume& volume)
{
    if (!world.valid) {
        return kInsideVolume;
    }
    constexpr double tol = 1e-3;
    unsigned v = kInsideVolume;
    if (world.min.x < -volume.width / 2 - tol)
        v |= kBeyondXMin;
    if (world.max.x > volume.width / 2 + tol)
        v |= kBeyondXMax;
    if (world.min.y < -volume.depth / 2 - tol)
        v |= kBeyondYMin;
    if (world.max.y > volume.depth / 2 + tol)
        v |= kBeyondYMax;
    if (world.min.z < -tol)
        v |= kBelowPlate;
    if (world.max.z > volume.height + tol)
        v |= kAboveTop;
    return v;
}

} // namespace resintinker::core
