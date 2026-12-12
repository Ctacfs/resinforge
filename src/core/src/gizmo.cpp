#include "resintinker/core/gizmo.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace resintinker::core {
namespace {

constexpr int kRingSegments = 64;
constexpr float kLineWidthPx = 3.0f;
constexpr float kHighlightWidthPx = 5.0f;
constexpr float kViewRingFactor = 1.2f;
constexpr float kPlaneMin = 0.25f;
constexpr float kPlaneMax = 0.45f;

constexpr std::array<Vec3, 3> kAxes{Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};
constexpr std::array<Vec3, 3> kAxisColors{Vec3{0.90f, 0.33f, 0.33f}, Vec3{0.45f, 0.80f, 0.35f},
                                          Vec3{0.38f, 0.58f, 0.98f}};
constexpr Vec3 kHighlight{1.0f, 0.85f, 0.30f};
constexpr Vec3 kNeutral{0.88f, 0.88f, 0.88f};

Vec3 dimmed(Vec3 c)
{
    return c * 0.35f + Vec3{0.12f, 0.12f, 0.12f};
}

// The two in-plane axes of a ring / plane whose normal is axis i.
std::pair<Vec3, Vec3> planeAxes(int i)
{
    return {kAxes[(i + 1) % 3], kAxes[(i + 2) % 3]};
}

float dist2(Vec2f a, Vec2f b)
{
    const float dx = a.x - b.x, dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

float distToSegment(Vec2f p, Vec2f a, Vec2f b)
{
    const float vx = b.x - a.x, vy = b.y - a.y;
    const float len2 = vx * vx + vy * vy;
    float t = len2 > 0.0f ? ((p.x - a.x) * vx + (p.y - a.y) * vy) / len2 : 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    return dist2(p, {a.x + vx * t, a.y + vy * t});
}

float cross2(Vec2f a, Vec2f b, Vec2f c)
{
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool inTriangle(Vec2f p, Vec2f a, Vec2f b, Vec2f c)
{
    const float d1 = cross2(p, a, b), d2 = cross2(p, b, c), d3 = cross2(p, c, a);
    const bool neg = d1 < 0 || d2 < 0 || d3 < 0;
    const bool pos = d1 > 0 || d2 > 0 || d3 > 0;
    return !(neg && pos);
}

struct Builder
{
    const GizmoView& view;
    std::vector<GizmoVertex>& out;

    void tri(Vec3 a, Vec3 b, Vec3 c, Vec3 col)
    {
        for (Vec3 p : {a, b, c}) {
            out.push_back({p.x, p.y, p.z, col.x, col.y, col.z});
        }
    }
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 col)
    {
        tri(a, b, c, col);
        tri(a, c, d, col);
    }
    // Screen-facing thick line.
    void line(Vec3 a, Vec3 b, Vec3 col, float widthPx)
    {
        const Vec3 mid = (a + b) * 0.5f;
        const Vec3 toEye = view.camera.eye() - mid;
        Vec3 side = cross(b - a, toEye);
        if (length(side) < 1e-9f) {
            return;
        }
        side = normalize(side) * (0.5f * widthPx * view.worldPerPixel(mid));
        quad(a - side, b - side, b + side, a + side, col);
    }
    void ring(Vec3 c, Vec3 u, Vec3 v, float r, Vec3 col, float widthPx)
    {
        for (int k = 0; k < kRingSegments; ++k) {
            const float a0 = 2.0f * kPi * static_cast<float>(k) / kRingSegments;
            const float a1 = 2.0f * kPi * static_cast<float>(k + 1) / kRingSegments;
            line(c + (u * std::cos(a0) + v * std::sin(a0)) * r, c + (u * std::cos(a1) + v * std::sin(a1)) * r,
                 col, widthPx);
        }
    }
    void cone(Vec3 base, Vec3 axis, float len, float radius, Vec3 col)
    {
        const Vec3 tip = base + axis * len;
        Vec3 u = std::abs(axis.z) < 0.9f ? cross(axis, {0, 0, 1}) : cross(axis, {1, 0, 0});
        u = normalize(u);
        const Vec3 v = cross(axis, u);
        constexpr int n = 16;
        for (int k = 0; k < n; ++k) {
            const float a0 = 2.0f * kPi * static_cast<float>(k) / n,
                        a1 = 2.0f * kPi * static_cast<float>(k + 1) / n;
            const Vec3 p0 = base + (u * std::cos(a0) + v * std::sin(a0)) * radius;
            const Vec3 p1 = base + (u * std::cos(a1) + v * std::sin(a1)) * radius;
            tri(p0, p1, tip, col);
            tri(p1, p0, base, col * 0.7f);
        }
    }
    void cube(Vec3 c, float h, Vec3 col)
    {
        const Vec3 x{h, 0, 0}, y{0, h, 0}, z{0, 0, h};
        quad(c - x - y + z, c + x - y + z, c + x + y + z, c - x + y + z, col);        // top
        quad(c - x - y - z, c - x + y - z, c + x + y - z, c + x - y - z, col * 0.6f); // bottom
        quad(c - x - y - z, c + x - y - z, c + x - y + z, c - x - y + z, col * 0.8f);
        quad(c + x + y - z, c - x + y - z, c - x + y + z, c + x + y + z, col * 0.8f);
        quad(c + x - y - z, c + x + y - z, c + x + y + z, c + x - y + z, col * 0.9f);
        quad(c - x + y - z, c - x - y - z, c - x - y + z, c - x + y + z, col * 0.9f);
    }
};

GizmoHandle axisHandle(int i)
{
    return static_cast<GizmoHandle>(static_cast<int>(GizmoHandle::AxisX) + i);
}
GizmoHandle planeHandle(int i) // normal axis i: X -> YZ, Y -> XZ, Z -> XY
{
    return i == 0 ? GizmoHandle::PlaneYZ : (i == 1 ? GizmoHandle::PlaneXZ : GizmoHandle::PlaneXY);
}
GizmoHandle ringHandle(int i)
{
    return static_cast<GizmoHandle>(static_cast<int>(GizmoHandle::RingX) + i);
}

bool zLockedHandle(GizmoHandle h)
{
    return h == GizmoHandle::AxisZ || h == GizmoHandle::PlaneXZ || h == GizmoHandle::PlaneYZ;
}

Vec3 colorFor(GizmoHandle h, Vec3 base, GizmoHandle highlight, bool locked)
{
    if (locked) {
        return dimmed(base);
    }
    return h == highlight ? kHighlight : base;
}

// Screen-facing ring basis for the view ring.
std::pair<Vec3, Vec3> viewPlane(const GizmoView& view)
{
    return {view.camera.right(), view.camera.up()};
}

} // namespace

std::optional<Vec2f> GizmoView::project(Vec3 p) const
{
    const Vec3 d = p - camera.eye();
    const float z = dot(d, camera.forward());
    if (z <= 1e-4f) {
        return std::nullopt;
    }
    const float t = std::tan(camera.fovY() * 0.5f);
    const float x = dot(d, camera.right()) / (z * t * aspect());
    const float y = dot(d, camera.up()) / (z * t);
    return Vec2f{(x + 1.0f) * 0.5f * width, (1.0f - y) * 0.5f * height};
}

Ray GizmoView::ray(Vec2f px) const
{
    return camera.rayThroughNdc(2.0f * px.x / std::max(width, 1.0f) - 1.0f,
                                1.0f - 2.0f * px.y / std::max(height, 1.0f), aspect());
}

float GizmoView::worldPerPixel(Vec3 p) const
{
    const float z = std::max(dot(p - camera.eye(), camera.forward()), 1e-3f);
    return 2.0f * z * std::tan(camera.fovY() * 0.5f) / std::max(height, 1.0f);
}

float gizmoScale(const GizmoView& view, Vec3 center)
{
    return view.worldPerPixel(center) * kGizmoSizePx;
}

int handleAxis(GizmoHandle h)
{
    switch (h) {
    case GizmoHandle::AxisX:
    case GizmoHandle::RingX:
    case GizmoHandle::PlaneYZ:
        return 0;
    case GizmoHandle::AxisY:
    case GizmoHandle::RingY:
    case GizmoHandle::PlaneXZ:
        return 1;
    case GizmoHandle::AxisZ:
    case GizmoHandle::RingZ:
    case GizmoHandle::PlaneXY:
        return 2;
    default:
        return -1;
    }
}

std::vector<GizmoVertex> buildGizmo(GizmoMode mode, const GizmoView& view, Vec3 center, GizmoHandle highlight,
                                    bool zLocked)
{
    std::vector<GizmoVertex> out;
    if (mode == GizmoMode::None) {
        return out;
    }
    Builder b{view, out};
    const float s = gizmoScale(view, center);
    auto width = [&](GizmoHandle h) { return h == highlight ? kHighlightWidthPx : kLineWidthPx; };

    if (mode == GizmoMode::Move || mode == GizmoMode::Scale) {
        for (int i = 0; i < 3; ++i) {
            const GizmoHandle h = axisHandle(i);
            const bool locked = mode == GizmoMode::Move && zLocked && zLockedHandle(h);
            const Vec3 col = colorFor(h, kAxisColors[i], highlight, locked);
            const Vec3 tip = center + kAxes[i] * s;
            if (mode == GizmoMode::Move) {
                b.line(center, center + kAxes[i] * (s * 0.8f), col, width(h));
                b.cone(center + kAxes[i] * (s * 0.8f), kAxes[i], s * 0.22f, s * 0.07f, col);
            } else {
                b.line(center, tip, col, width(h));
                b.cube(tip, s * 0.06f, col);
            }
        }
    }
    if (mode == GizmoMode::Move) {
        for (int i = 0; i < 3; ++i) {
            const GizmoHandle h = planeHandle(i);
            const bool locked = zLocked && zLockedHandle(h);
            const Vec3 col = colorFor(h, kAxisColors[i] * 0.85f, highlight, locked);
            const auto [u, v] = planeAxes(i);
            const Vec3 a = center + (u * kPlaneMin + v * kPlaneMin) * s;
            const Vec3 bb = center + (u * kPlaneMax + v * kPlaneMin) * s;
            const Vec3 c = center + (u * kPlaneMax + v * kPlaneMax) * s;
            const Vec3 d = center + (u * kPlaneMin + v * kPlaneMax) * s;
            b.quad(a, bb, c, d, col);
            b.quad(a, d, c, bb, col);
        }
    }
    if (mode == GizmoMode::Rotate) {
        for (int i = 0; i < 3; ++i) {
            const GizmoHandle h = ringHandle(i);
            const auto [u, v] = planeAxes(i);
            b.ring(center, u, v, s, colorFor(h, kAxisColors[i], highlight, false), width(h));
        }
        const auto [u, v] = viewPlane(view);
        b.ring(center, u, v, s * kViewRingFactor, colorFor(GizmoHandle::RingView, kNeutral, highlight, false),
               width(GizmoHandle::RingView));
    }
    if (mode == GizmoMode::Scale) {
        b.cube(center, s * 0.08f, colorFor(GizmoHandle::Uniform, kNeutral, highlight, false));
    }
    return out;
}

GizmoHandle hitTest(GizmoMode mode, const GizmoView& view, Vec3 center, Vec2f cursor, bool zLocked)
{
    if (mode == GizmoMode::None) {
        return GizmoHandle::None;
    }
    const auto c = view.project(center);
    if (!c) {
        return GizmoHandle::None;
    }
    const float s = gizmoScale(view, center);
    GizmoHandle best = GizmoHandle::None;
    float bestDist = kGizmoHitPx;
    auto consider = [&](GizmoHandle h, float d) {
        if (d < bestDist) {
            bestDist = d;
            best = h;
        }
    };
    auto projected = [&](Vec3 p) { return view.project(p); };

    if (mode == GizmoMode::Move) {
        // Plane squares first: inside the projected square wins outright.
        for (int i = 0; i < 3; ++i) {
            const GizmoHandle h = planeHandle(i);
            if (zLocked && zLockedHandle(h)) {
                continue;
            }
            const auto [u, v] = planeAxes(i);
            const auto a = projected(center + (u * kPlaneMin + v * kPlaneMin) * s);
            const auto bb = projected(center + (u * kPlaneMax + v * kPlaneMin) * s);
            const auto cc = projected(center + (u * kPlaneMax + v * kPlaneMax) * s);
            const auto d = projected(center + (u * kPlaneMin + v * kPlaneMax) * s);
            if (a && bb && cc && d && (inTriangle(cursor, *a, *bb, *cc) || inTriangle(cursor, *a, *cc, *d))) {
                return h;
            }
        }
    }
    if (mode == GizmoMode::Scale && dist2(cursor, *c) < 12.0f) {
        return GizmoHandle::Uniform;
    }
    if (mode == GizmoMode::Move || mode == GizmoMode::Scale) {
        for (int i = 0; i < 3; ++i) {
            const GizmoHandle h = axisHandle(i);
            if (mode == GizmoMode::Move && zLocked && zLockedHandle(h)) {
                continue;
            }
            const auto from = projected(center + kAxes[i] * (s * 0.15f));
            const auto tip = projected(center + kAxes[i] * s);
            if (!from || !tip) {
                continue;
            }
            const float tipBonus = mode == GizmoMode::Scale ? 4.0f : 3.0f; // the cube / cone is wider
            consider(h, std::min(distToSegment(cursor, *from, *tip), dist2(cursor, *tip) - tipBonus));
        }
    }
    if (mode == GizmoMode::Rotate) {
        auto ringDist = [&](Vec3 u, Vec3 v, float r) {
            float d = std::numeric_limits<float>::max();
            std::optional<Vec2f> prev;
            for (int k = 0; k <= kRingSegments; ++k) {
                const float a = 2.0f * kPi * static_cast<float>(k) / kRingSegments;
                const auto p = projected(center + (u * std::cos(a) + v * std::sin(a)) * r);
                if (p && prev) {
                    d = std::min(d, distToSegment(cursor, *prev, *p));
                }
                prev = p;
            }
            return d;
        };
        for (int i = 0; i < 3; ++i) {
            const auto [u, v] = planeAxes(i);
            consider(ringHandle(i), ringDist(u, v, s));
        }
        const auto [u, v] = viewPlane(view);
        consider(GizmoHandle::RingView, ringDist(u, v, s * kViewRingFactor));
    }
    return best;
}

std::optional<float> axisDragDistance(const GizmoView& view, Vec3 origin, Vec3 axis, Vec2f start, Vec2f now)
{
    auto param = [&](Vec2f px) -> std::optional<float> {
        const Ray r = view.ray(px);
        const Vec3 w0 = origin - r.origin;
        const float b = dot(axis, r.direction);
        const float denom = 1.0f - b * b;
        if (denom < 1e-4f) {
            return std::nullopt;
        }
        const float d = dot(axis, w0);
        const float e = dot(r.direction, w0);
        return (b * e - d) / denom;
    };
    const auto t0 = param(start);
    const auto t1 = param(now);
    if (!t0 || !t1) {
        return std::nullopt;
    }
    return *t1 - *t0;
}

std::optional<Vec3> planeDragDelta(const GizmoView& view, Vec3 origin, Vec3 normal, Vec2f start, Vec2f now)
{
    auto hit = [&](Vec2f px) -> std::optional<Vec3> {
        const Ray r = view.ray(px);
        const float denom = dot(normal, r.direction);
        if (std::abs(denom) < 0.05f) {
            return std::nullopt; // edge-on
        }
        const float t = dot(origin - r.origin, normal) / denom;
        if (t <= 0.0f) {
            return std::nullopt;
        }
        return r.origin + r.direction * t;
    };
    const auto a = hit(start);
    const auto b = hit(now);
    if (!a || !b) {
        return std::nullopt;
    }
    return *b - *a;
}

float ringDragAngle(const GizmoView& view, Vec3 center, Vec3 axis, Vec2f start, Vec2f now)
{
    const Vec3 toEye = normalize(view.camera.eye() - center);
    const float facing = dot(axis, toEye);
    if (std::abs(facing) > 0.17f) { // more than ~10 degrees from edge-on: use the ring plane
        if (const auto d = planeDragDelta(view, center, axis, start, now)) {
            const Ray r0 = view.ray(start);
            const float t0 = dot(center - r0.origin, axis) / dot(axis, r0.direction);
            const Vec3 a = r0.origin + r0.direction * t0 - center;
            const Vec3 b = a + *d;
            return std::atan2(dot(cross(a, b), axis), dot(a, b));
        }
    }
    const auto c = view.project(center);
    if (!c) {
        return 0.0f;
    }
    // Screen angle, counter-clockwise positive (y up).
    const float ax = start.x - c->x, ay = c->y - start.y;
    const float bx = now.x - c->x, by = c->y - now.y;
    const float screen = std::atan2(ax * by - ay * bx, ax * bx + ay * by);
    return facing < 0.0f ? -screen : screen;
}

float axisScaleRatio(const GizmoView& view, Vec3 center, Vec3 axis, Vec2f start, Vec2f now)
{
    const auto c = view.project(center);
    const auto tip = view.project(center + axis * gizmoScale(view, center));
    if (!c || !tip) {
        return 1.0f;
    }
    float dx = tip->x - c->x, dy = tip->y - c->y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1.0f) {
        return uniformScaleRatio(view, center, start, now); // axis seen end-on
    }
    dx /= len;
    dy /= len;
    const float s0 = (start.x - c->x) * dx + (start.y - c->y) * dy;
    const float s1 = (now.x - c->x) * dx + (now.y - c->y) * dy;
    if (std::abs(s0) < 2.0f) {
        return 1.0f;
    }
    return std::max(s1 / s0, 0.01f);
}

float uniformScaleRatio(const GizmoView& view, Vec3 center, Vec2f start, Vec2f now)
{
    const auto c = view.project(center);
    if (!c) {
        return 1.0f;
    }
    const float d0 = dist2(start, *c);
    if (d0 < 2.0f) {
        return 1.0f;
    }
    return std::max(dist2(now, *c) / d0, 0.01f);
}

float AngleUnwrapper::update(float raw)
{
    float d = raw - m_last;
    while (d > kPi) {
        d -= 2.0f * kPi;
    }
    while (d < -kPi) {
        d += 2.0f * kPi;
    }
    m_total += d;
    m_last = raw;
    return m_total;
}

float snapTo(float value, float step)
{
    return step > 0.0f ? std::round(value / step) * step : value;
}

} // namespace resintinker::core
