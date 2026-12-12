#include "resintinker/core/support.hpp"

#include "resintinker/core/bvh.hpp"
#include "resintinker/core/scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <tuple>
#include <unordered_map>

namespace resintinker::core {
namespace {

constexpr int kStemSides = 12;
constexpr int kSphereRings = 4;
constexpr int kSphereSegments = 8;
constexpr int kRaftArcSteps = 24;         // per full turn
constexpr double kMaxColumnNormalZ = 0.3; // steeper upward-facing surfaces cannot hold a column
constexpr double kBaseOverlap = 0.05;     // base sinks into the raft so the union is solid
constexpr Vec3d kUp{0, 0, 1};

struct Trig
{
    double ringCos[kStemSides], ringSin[kStemSides];
    Vec3d sphere[kSphereRings + 1][kSphereSegments]; // unit sphere points
    Trig()
    {
        for (int k = 0; k < kStemSides; ++k) {
            ringCos[k] = std::cos(2.0 * kPiD * k / kStemSides);
            ringSin[k] = std::sin(2.0 * kPiD * k / kStemSides);
        }
        for (int r = 0; r <= kSphereRings; ++r) {
            const double theta = kPiD * r / kSphereRings;
            for (int s = 0; s < kSphereSegments; ++s) {
                const double phi = 2.0 * kPiD * s / kSphereSegments;
                sphere[r][s] = {std::sin(theta) * std::cos(phi), std::sin(theta) * std::sin(phi),
                                std::cos(theta)};
            }
        }
    }
};
const Trig& trig()
{
    static const Trig t;
    return t;
}

class Builder
{
public:
    explicit Builder(std::vector<float>& out) : m_out(out) {}

    void tri(Vec3d a, Vec3d b, Vec3d c)
    {
        for (const Vec3d& v : {a, b, c}) {
            m_out.push_back(static_cast<float>(v.x));
            m_out.push_back(static_cast<float>(v.y));
            m_out.push_back(static_cast<float>(v.z));
        }
    }

    // Closed cylinder with 8 sides (braces: thin, many of them).
    void cylinder8(Vec3d p0, Vec3d p1, double r)
    {
        constexpr int n = 8;
        const Vec3d axis = p1 - p0;
        const double len = length(axis);
        if (len < 1e-9) {
            return;
        }
        const Vec3d w = axis * (1.0 / len);
        const Vec3d helper = std::abs(w.z) < 0.9 ? Vec3d{0, 0, 1} : Vec3d{1, 0, 0};
        const Vec3d u = normalize(cross(helper, w));
        const Vec3d v = cross(w, u);
        static const auto ring = [] {
            std::array<std::pair<double, double>, n> out{};
            for (int k = 0; k < n; ++k) {
                const double a = 2.0 * std::numbers::pi * k / n;
                out[k] = {std::cos(a), std::sin(a)};
            }
            return out;
        }();
        Vec3d ring0[n];
        Vec3d ring1[n];
        for (int k = 0; k < n; ++k) {
            const Vec3d dir = u * (ring[k].first * r) + v * (ring[k].second * r);
            ring0[k] = p0 + dir;
            ring1[k] = p1 + dir;
        }
        for (int k = 0; k < n; ++k) {
            const int m = (k + 1) % n;
            tri(ring0[k], ring0[m], ring1[m]);
            tri(ring0[k], ring1[m], ring1[k]);
            tri(p0, ring0[m], ring0[k]);
            tri(p1, ring1[k], ring1[m]);
        }
    }

    // Closed truncated cone from p0 (radius r0) to p1 (radius r1).
    void frustum(Vec3d p0, double r0, Vec3d p1, double r1)
    {
        const Vec3d axis = p1 - p0;
        const double len = length(axis);
        if (len < 1e-9) {
            return;
        }
        const Vec3d w = axis * (1.0 / len);
        const Vec3d helper = std::abs(w.z) < 0.9 ? Vec3d{0, 0, 1} : Vec3d{1, 0, 0};
        const Vec3d u = normalize(cross(helper, w));
        const Vec3d v = cross(w, u); // u x v = w
        Vec3d ring0[kStemSides];
        Vec3d ring1[kStemSides];
        const Trig& tr = trig();
        for (int k = 0; k < kStemSides; ++k) {
            const Vec3d dir = u * tr.ringCos[k] + v * tr.ringSin[k];
            ring0[k] = p0 + dir * r0;
            ring1[k] = p1 + dir * r1;
        }
        for (int k = 0; k < kStemSides; ++k) {
            const int n = (k + 1) % kStemSides;
            tri(ring0[k], ring0[n], ring1[n]);
            tri(ring0[k], ring1[n], ring1[k]);
            tri(p0, ring0[n], ring0[k]);
            tri(p1, ring1[k], ring1[n]);
        }
    }

    void sphere(Vec3d c, double r)
    {
        const Trig& tr = trig();
        auto point = [&](int ring, int seg) { return c + tr.sphere[ring][seg % kSphereSegments] * r; };
        for (int ring = 0; ring < kSphereRings; ++ring) {
            for (int seg = 0; seg < kSphereSegments; ++seg) {
                const Vec3d a = point(ring, seg), b = point(ring + 1, seg), cc = point(ring + 1, seg + 1),
                            d = point(ring, seg + 1);
                if (ring != kSphereRings - 1) {
                    tri(a, b, cc);
                }
                if (ring != 0) {
                    tri(a, cc, d);
                }
            }
        }
    }

    // Closed prism between two counter-clockwise rings with the same vertex count.
    void prism(const std::vector<Vec2d>& bottom, double z0, const std::vector<Vec2d>& top, double z1)
    {
        const std::size_t n = bottom.size();
        if (n < 3 || top.size() != n) {
            return;
        }
        auto b = [&](std::size_t i) { return Vec3d{bottom[i % n].x, bottom[i % n].y, z0}; };
        auto t = [&](std::size_t i) { return Vec3d{top[i % n].x, top[i % n].y, z1}; };
        for (std::size_t i = 0; i < n; ++i) {
            tri(b(i), b(i + 1), t(i + 1));
            tri(b(i), t(i + 1), t(i));
            if (i >= 1 && i + 1 < n) {
                tri(t(0), t(i), t(i + 1));
                tri(b(0), b(i + 1), b(i));
            }
        }
    }

private:
    std::vector<float>& m_out;
};

double cross2(Vec2d o, Vec2d a, Vec2d b)
{
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

// Counter-clockwise convex hull without collinear points (Andrew's monotone chain).
std::vector<Vec2d> convexHull(std::vector<Vec2d> p)
{
    std::sort(p.begin(), p.end(), [](Vec2d a, Vec2d b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    p.erase(std::unique(
                p.begin(), p.end(),
                [](Vec2d a, Vec2d b) { return std::abs(a.x - b.x) < 1e-9 && std::abs(a.y - b.y) < 1e-9; }),
            p.end());
    if (p.size() < 3) {
        return p;
    }
    std::vector<Vec2d> h(2 * p.size());
    std::size_t k = 0;
    for (const Vec2d& pt : p) {
        while (k >= 2 && cross2(h[k - 2], h[k - 1], pt) <= 1e-12) {
            --k;
        }
        h[k++] = pt;
    }
    for (std::size_t i = p.size() - 1, lower = k + 1; i > 0; --i) {
        const Vec2d& pt = p[i - 1];
        while (k >= lower && cross2(h[k - 2], h[k - 1], pt) <= 1e-12) {
            --k;
        }
        h[k++] = pt;
    }
    h.resize(k - 1);
    return h;
}

// Hull offset by `r` (Minkowski sum with a sampled disc). The vertex count depends only on the hull's angles,
// so offsets of one hull by different radii can be joined into a prism.
std::vector<Vec2d> offsetHull(const std::vector<Vec2d>& hull, double r)
{
    std::vector<Vec2d> out;
    const double step = 2.0 * kPiD / kRaftArcSteps;
    if (hull.size() == 1) {
        for (int i = 0; i < kRaftArcSteps; ++i) {
            out.push_back({hull[0].x + r * std::cos(i * step), hull[0].y + r * std::sin(i * step)});
        }
        return out;
    }
    const std::size_t n = hull.size();
    for (std::size_t i = 0; i < n; ++i) {
        const Vec2d prev = hull[(i + n - 1) % n], cur = hull[i], next = hull[(i + 1) % n];
        const double a0 =
            std::atan2(-(cur.x - prev.x), cur.y - prev.y); // outward normal of the incoming edge
        double a1 = std::atan2(-(next.x - cur.x), next.y - cur.y);
        while (a1 < a0) {
            a1 += 2.0 * kPiD;
        }
        const int steps = std::max(1, static_cast<int>(std::ceil((a1 - a0) / step - 1e-9)));
        for (int j = 0; j <= steps; ++j) {
            const double a = a0 + (a1 - a0) * j / steps;
            out.push_back({cur.x + r * std::cos(a), cur.y + r * std::sin(a)});
        }
    }
    return out;
}

Vec3d toD(Vec3 v)
{
    return {v.x, v.y, v.z};
}
Vec3 toF(Vec3d v)
{
    return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)};
}

void emitSupport(Builder& tips, Builder& b, Builder& steep, const BuiltSupport& s, const SupportParams& p,
                 const SupportPlate& plate, SupportKind kind)
{
    const double rs = s.stemRadius;
    const double rc = s.contactRadius;
    auto tip = [&](Vec3d contact, Vec3d end, double r, Builder& to) {
        const Vec3d d = normalize(end - contact);
        to.frustum(contact - d * p.penetration, rc, end, r);
        to.sphere(end, r);
    };
    tip(s.contactA, s.tipA, rs, s.tipSteep ? steep : tips);
    if (kind == SupportKind::Bridge) {
        tip(s.contactB, s.tipB, rs, tips);
        b.frustum(s.tipA, rs, s.tipB, rs);
        return;
    }
    for (const BuiltSupport::Branch& br : s.branches) {
        tip(br.contact, br.end, s.branchRadius, tips);
        (br.steep ? steep : b).frustum(br.end, s.branchRadius, br.node, s.branchRadius);
    }
    if (s.onModel) {
        b.frustum(s.trunkTop, rs, s.tipB, rs);
        tip(s.contactB, s.tipB, rs, tips);
        return;
    }
    const double raftTop = plate.raftTop();
    const Vec3d bottom{s.foot.x, s.foot.y, raftTop - (plate.raft ? kBaseOverlap : 0.0)};
    b.frustum(bottom, rs, s.trunkTop, rs);
    b.frustum(bottom, p.baseDiameter * 0.5, {s.foot.x, s.foot.y, raftTop + p.baseHeight}, rs);
}

} // namespace

std::string SupportParams::validate() const
{
    auto inRange = [](double v, double lo, double hi) { return std::isfinite(v) && v >= lo && v <= hi; };
    if (!inRange(contactDiameter, kMinDiameter, kMaxDiameter)) {
        return "contact diameter out of range";
    }
    if (!inRange(stemDiameter, kMinDiameter, kMaxDiameter)) {
        return "stem diameter out of range";
    }
    if (!inRange(baseDiameter, stemDiameter, kMaxDiameter)) {
        return "base diameter must be at least the stem diameter";
    }
    if (!inRange(penetration, 0.0, 5.0)) {
        return "penetration out of range";
    }
    if (!inRange(tipLength, 0.1, kMaxLength)) {
        return "tip length out of range";
    }
    if (!inRange(baseHeight, 0.0, kMaxLength)) {
        return "base height out of range";
    }
    if (!inRange(branchDiameter, kMinDiameter, kMaxDiameter)) {
        return "branch diameter out of range";
    }
    if (!inRange(maxBranchAngle, 10.0, 80.0)) {
        return "maximum branch angle out of range";
    }
    if (!inRange(braceDiameter, kMinDiameter, kMaxDiameter)) {
        return "brace diameter out of range";
    }
    if (!inRange(braceMaxDistance, 1.0, kMaxLength)) {
        return "brace distance out of range";
    }
    if (!inRange(braceMaxUnbraced, 1.0, kMaxLength * 4)) {
        return "unbraced length out of range";
    }
    if (!inRange(braceMaxAngle, 10.0, 80.0)) {
        return "maximum brace angle out of range";
    }
    if (!inRange(braceMaxLinks, 0.0, 8.0) || braceMaxLinks != std::round(braceMaxLinks)) {
        return "braces per trunk must be a whole number from 0 to 8";
    }
    return {};
}

const std::vector<SupportField>& supportFields()
{
    static const std::vector<SupportField> fields{
        // Order: the panel shows the groups in this order, the fields of a group in this order.
        {"contactDiameter", "Contact diameter", SupportParams::kMinDiameter, 5.0, 0.05,
         &SupportParams::contactDiameter, "tip"},
        {"penetration", "Penetration", 0.0, 5.0, 0.05, &SupportParams::penetration, "tip"},
        {"tipLength", "Tip length", 0.1, SupportParams::kMaxLength, 0.1, &SupportParams::tipLength, "tip"},
        {"stemDiameter", "Stem diameter", SupportParams::kMinDiameter, SupportParams::kMaxDiameter, 0.1,
         &SupportParams::stemDiameter, "stem"},
        {"branchDiameter", "Branch diameter", SupportParams::kMinDiameter, SupportParams::kMaxDiameter, 0.1,
         &SupportParams::branchDiameter, "stem"},
        {"maxBranchAngle", "Max branch angle", 10.0, 80.0, 5.0, &SupportParams::maxBranchAngle, "stem"},
        {"baseDiameter", "Base diameter", SupportParams::kMinDiameter, SupportParams::kMaxDiameter, 0.1,
         &SupportParams::baseDiameter, "base"},
        {"baseHeight", "Base height", 0.0, SupportParams::kMaxLength, 0.1, &SupportParams::baseHeight, "base"},
        {"braceDiameter", "Brace diameter", SupportParams::kMinDiameter, SupportParams::kMaxDiameter, 0.1,
         &SupportParams::braceDiameter, "bracing"},
        {"braceMaxDistance", "Max distance between trunks", 1.0, SupportParams::kMaxLength, 0.5,
         &SupportParams::braceMaxDistance, "bracing"},
        {"braceMaxUnbraced", "Max trunk length without a brace", 1.0, SupportParams::kMaxLength * 4, 0.5,
         &SupportParams::braceMaxUnbraced, "bracing"},
        {"braceMaxLinks", "Max braces per trunk", 0.0, 8.0, 1.0, &SupportParams::braceMaxLinks, "bracing"},
        {"braceMaxAngle", "Max brace angle", 10.0, 80.0, 5.0, &SupportParams::braceMaxAngle, "bracing"},
    };
    return fields;
}

std::vector<FieldError> SupportProfile::validate() const
{
    std::vector<FieldError> errors;
    if (name.empty()) {
        errors.push_back({"name", "name must not be empty"});
    }
    for (const SupportField& f : supportFields()) {
        const double v = params.*f.member;
        if (!std::isfinite(v) || v < f.min || v > f.max) {
            errors.push_back({f.key, "must be between " + std::to_string(f.min).substr(0, 4) + " and " +
                                         std::to_string(f.max).substr(0, 4)});
        }
    }
    if (params.baseDiameter < params.stemDiameter) {
        errors.push_back({"baseDiameter", "must be at least the stem diameter"});
    }
    return errors;
}

namespace {
SupportProfile makeProfile(const char* name, double contact, double stem, double base, double branch, double brace,
                           double braceSpan, double links)
{
    SupportProfile p;
    p.name = name;
    p.params.contactDiameter = contact;
    p.params.stemDiameter = stem;
    p.params.baseDiameter = base;
    p.params.branchDiameter = branch;
    p.params.braceDiameter = brace;
    p.params.braceMaxDistance = braceSpan;
    p.params.braceMaxUnbraced = braceSpan;
    p.params.braceMaxLinks = links;
    return p;
}
} // namespace

SupportProfile lightSupports()
{
    return makeProfile("Light", 0.25, 0.8, 2.4, 0.6, 0.5, 10.0, 2);
}
SupportProfile mediumSupports()
{
    return makeProfile("Medium", 0.35, 1.0, 3.0, 0.7, 0.6, 10.0, 2);
}
SupportProfile heavySupports()
{
    return makeProfile("Heavy", 0.5, 1.4, 4.0, 1.0, 0.8, 12.0, 3);
}

const Support* SupportSet::find(SupportId id) const
{
    for (const Support& s : supports) {
        if (s.id == id) {
            return &s;
        }
    }
    return nullptr;
}

void SupportPlate::clamp()
{
    auto c = [](double& v, double lo, double hi) { v = std::isfinite(v) ? std::clamp(v, lo, hi) : lo; };
    c(raftThickness, 0.2, 5.0);
    c(raftMargin, 0.0, 20.0);
    c(raftChamfer, -10.0, 10.0);
    c(lift, 0.0, 50.0);
}

bool isZRotationOrIdentity(const Mat3d& before, const Mat3d& after)
{
    const Mat3d r = after * before.inverse();
    constexpr double eps = 1e-6;
    const auto& m = r.m;
    if (std::abs(m[0][2]) > eps || std::abs(m[1][2]) > eps || std::abs(m[2][0]) > eps ||
        std::abs(m[2][1]) > eps || std::abs(m[2][2] - 1.0) > eps) {
        return false;
    }
    return std::abs(m[0][0] * m[0][0] + m[1][0] * m[1][0] - 1.0) < eps &&
           std::abs(m[0][1] * m[0][1] + m[1][1] * m[1][1] - 1.0) < eps &&
           std::abs(m[0][0] * m[0][1] + m[1][0] * m[1][1]) < eps &&
           m[0][0] * m[1][1] - m[0][1] * m[1][0] > 0.0;
}

std::string supportProblemText(SupportProblem p)
{
    switch (p) {
    case SupportProblem::None:
        return {};
    case SupportProblem::FacesUp:
        return "the surface faces up: a column cannot reach it (use a bridge)";
    case SupportProblem::BelowRaft:
        return "the tip is below the raft";
    case SupportProblem::BridgeTooShort:
        return "the bridge ends are too close";
    case SupportProblem::BridgeBlocked:
        return "the bridge passes through the model";
    case SupportProblem::BranchFacesUp:
        return "a branch tip is on a surface facing up";
    case SupportProblem::BranchBelowNode:
        return "a branch starts below its node on the trunk";
    case SupportProblem::NodeBelowFoot:
        return "a branch node is below the bottom of the trunk";
    case SupportProblem::BranchBlocked:
        return "a branch passes through the model";
    case SupportProblem::TrunkAboveTip:
        return "the trunk top is not below the contact point";
    }
    return {};
}

std::optional<SurfaceHit> castRay(const std::vector<PlacedObject>& objects, Vec3d origin, Vec3d dir,
                                  std::optional<ZRange> clip)
{
    std::optional<SurfaceHit> best;
    for (std::size_t i = 0; i < objects.size(); ++i) {
        const PlacedObject& o = objects[i];
        if (!o.bvh) {
            continue;
        }
        const Mat3d inv = o.linear.inverse();
        const Vec3d lo = inv * (origin - o.translation);
        const Vec3d ld = inv * dir;
        const float tMax = best ? static_cast<float>(best->t) : 3.0e38f;
        auto hit = o.bvh->intersect(toF(lo), toF(ld), 1e-5f, tMax);
        // Clipped away in the view: continue behind the hit.
        while (hit && clip && !clip->contains((origin + dir * double(hit->t)).z)) {
            hit = o.bvh->intersect(toF(lo), toF(ld), hit->t * (1.0f + 1e-6f) + 1e-5f, tMax);
        }
        if (!hit) {
            continue;
        }
        SurfaceHit h;
        h.objectIndex = i;
        h.t = hit->t;
        h.world = origin + dir * h.t;
        h.local.point = lo + ld * h.t;
        h.local.normal = toD(hit->normal);
        h.worldNormal = normalize(inv.transposed() * h.local.normal);
        best = h;
    }
    return best;
}

BuiltSupport resolveSupport(const Support& s, const PlacedObject& self,
                            const std::vector<PlacedObject>& objects, const SupportPlate& plate)
{
    BuiltSupport out;
    out.id = s.id;
    out.kind = s.kind;
    out.stemRadius = s.params.stemDiameter * 0.5;
    out.contactRadius = s.params.contactDiameter * 0.5;
    const Mat3d normalMatrix = self.linear.inverse().transposed();
    auto world = [&](const SupportTip& t, Vec3d& contact, Vec3d& end) {
        contact = self.linear * t.point + self.translation;
        const Vec3d n = normalize(normalMatrix * t.normal);
        end = contact + n * s.params.tipLength;
        return n;
    };
    const Vec3d na = world(s.a, out.contactA, out.tipA);
    if (s.kind == SupportKind::Bridge) {
        world(s.b, out.contactB, out.tipB);
        const Vec3d span = out.tipB - out.tipA;
        const double len = length(span);
        if (len < s.params.stemDiameter) {
            out.problem = SupportProblem::BridgeTooShort;
        } else if (const auto hit = castRay(objects, out.tipA, span * (1.0 / len)); hit && hit->t < len) {
            out.problem = SupportProblem::BridgeBlocked;
        }
        return out;
    }
    const double raftTop = plate.raftTop();
    out.branchRadius = s.params.branchDiameter * 0.5;
    if (s.trunkTop) {
        out.trunkTop = self.linear * *s.trunkTop + self.translation;
        out.tipA = out.trunkTop; // the cone runs from the contact straight to the trunk top
        out.tipSteep = isSteep(out.trunkTop, out.contactA, s.params.maxBranchAngle);
    } else {
        out.trunkTop = out.tipA;
    }
    for (const SupportBranch& sb : s.branches) {
        BuiltSupport::Branch br;
        const Vec3d n = world(sb.tip, br.contact, br.end);
        br.node = out.trunkTop - kUp * sb.nodeDepth;
        br.steep = isSteep(br.node, br.end, s.params.maxBranchAngle);
        out.branches.push_back(br);
        if (n.z > kMaxColumnNormalZ && out.problem == SupportProblem::None) {
            out.problem = SupportProblem::BranchFacesUp;
        }
    }
    auto fail = [&](SupportProblem p) {
        if (out.problem == SupportProblem::None) {
            out.problem = p;
        }
        return out;
    };
    if (na.z > kMaxColumnNormalZ) {
        out.problem = SupportProblem::FacesUp;
        return out;
    }
    if (s.trunkTop && out.trunkTop.z > out.contactA.z - kMinTipDrop + 1e-9) {
        return fail(SupportProblem::TrunkAboveTip);
    }
    if (out.tipA.z < raftTop + s.params.baseHeight || out.trunkTop.z < raftTop + s.params.baseHeight) {
        return fail(SupportProblem::BelowRaft);
    }
    const double drop = out.trunkTop.z - raftTop;
    if (const auto hit = castRay(objects, out.trunkTop, {0, 0, -1}); hit && hit->t < drop) {
        out.onModel = true;
        out.contactB = hit->world;
        const double gap = out.trunkTop.z - hit->world.z;
        out.tipB = hit->world + kUp * std::min(s.params.tipLength, gap * 0.5);
    } else {
        out.foot = {out.trunkTop.x, out.trunkTop.y, raftTop};
    }
    const double lowest = out.lowestNodeZ(s.params, plate);
    for (const BuiltSupport::Branch& br : out.branches) {
        if (br.node.z > br.end.z + 1e-6) {
            return fail(SupportProblem::BranchBelowNode);
        }
        if (br.node.z < lowest - 1e-6) {
            return fail(SupportProblem::NodeBelowFoot);
        }
        const Vec3d span = br.node - br.end;
        const double len = length(span);
        if (len > out.stemRadius) {
            if (const auto hit = castRay(objects, br.end, span * (1.0 / len));
                hit && hit->t < len - out.stemRadius) {
                return fail(SupportProblem::BranchBlocked);
            }
        }
    }
    return out;
}

bool isSteep(Vec3d lower, Vec3d upper, double maxAngleDeg)
{
    const Vec3d v = upper - lower;
    const double len = length(v);
    if (len < 1e-9) {
        return false;
    }
    const double angle = std::acos(std::clamp(v.z / len, -1.0, 1.0)) * 180.0 / kPiD;
    return angle > maxAngleDeg + 0.5;
}

bool BuiltSupport::steep() const
{
    if (tipSteep) {
        return true;
    }
    return std::any_of(branches.begin(), branches.end(), [](const Branch& b) { return b.steep; });
}

double BuiltSupport::lowestNodeZ(const SupportParams& p, const SupportPlate& plate) const
{
    return onModel ? tipB.z + stemRadius : plate.raftTop() + p.baseHeight;
}

BranchPlan planBranch(const Support& s, const SupportTip& tip, const PlacedObject& self,
                      const std::vector<PlacedObject>& objects, const SupportPlate& plate)
{
    constexpr double kNodeMargin = 1.0; // mm above the lowest allowed node
    BranchPlan out;
    const Vec3d n = normalize(self.linear.inverse().transposed() * tip.normal);
    out.contact = self.linear * tip.point + self.translation;
    out.end = out.contact + n * s.params.tipLength;
    out.node = out.end;
    if (s.kind == SupportKind::Bridge) {
        out.reason = "branches need a column, not a bridge";
        return out;
    }
    const BuiltSupport b = resolveSupport(s, self, objects, plate);
    if (b.problem != SupportProblem::None) {
        out.reason = "the support is invalid: " + supportProblemText(b.problem);
        return out;
    }
    if (n.z > kMaxColumnNormalZ) {
        out.reason = "the surface faces up: a branch cannot reach it";
        return out;
    }
    const double d = std::hypot(out.end.x - b.trunkTop.x, out.end.y - b.trunkTop.y);
    const double tanA = std::tan(s.params.maxBranchAngle * kPiD / 180.0);
    double nodeZ = d < b.stemRadius ? out.end.z : out.end.z - d / tanA;
    nodeZ = std::min(nodeZ, b.trunkTop.z);
    out.node = {b.trunkTop.x, b.trunkTop.y, nodeZ};
    if (nodeZ < b.lowestNodeZ(s.params, plate) + kNodeMargin) {
        out.reason = "the point is too far from the trunk";
        return out;
    }
    const Vec3d span = out.node - out.end;
    const double len = length(span);
    if (len > b.stemRadius) {
        if (const auto hit = castRay(objects, out.end, span * (1.0 / len));
            hit && hit->t < len - b.stemRadius) {
            out.reason = "the branch would pass through the model";
            return out;
        }
    }
    out.branch = SupportBranch{tip, b.trunkTop.z - nodeZ};
    return out;
}

SupportGeometry buildSupportChunk(const PlacedObject& self, const std::vector<PlacedObject>& objects,
                                  const SupportPlate& plate, std::size_t first, std::size_t count,
                                  const std::vector<SupportId>& selectedIds, SupportId activeId)
{
    SupportGeometry g;
    if (!self.object || !self.object->supports) {
        return g;
    }
    const auto& all = self.object->supports->supports;
    first = std::min(first, all.size());
    const std::size_t last = std::min(all.size(), first + count);
    std::vector<float> tips, stems, invalid, selTips, selStems, actTips, actStems, steep;
    tips.reserve((last - first) * 100 * 9);  // 96 triangles per column tip end
    stems.reserve((last - first) * 100 * 9); // 96 per stem with base
    Builder bt(tips), bv(stems), bi(invalid), bst(selTips), bss(selStems), bat(actTips), bas(actStems),
        bsp(steep);
    for (std::size_t k = first; k < last; ++k) {
        const Support& s = all[k];
        BuiltSupport b = resolveSupport(s, self, objects, plate);
        if (b.problem != SupportProblem::None) {
            ++g.invalidCount;
            // Still show where it is: the tip(s) only.
            Builder& out = bi;
            const double r = s.params.stemDiameter * 0.5;
            out.frustum(b.contactA, s.params.contactDiameter * 0.5, b.tipA, r);
            out.sphere(b.tipA, r);
            if (s.kind == SupportKind::Bridge) {
                out.frustum(b.contactB, s.params.contactDiameter * 0.5, b.tipB, r);
                out.frustum(b.tipA, r, b.tipB, r);
            }
            for (const BuiltSupport::Branch& x : b.branches) {
                out.frustum(x.contact, s.params.contactDiameter * 0.5, x.end, b.branchRadius);
                out.frustum(x.end, b.branchRadius, x.node, b.branchRadius);
            }
        } else {
            const bool isActive = activeId != 0 && s.id == activeId;
            const bool isSelected =
                !isActive && std::find(selectedIds.begin(), selectedIds.end(), s.id) != selectedIds.end();
            emitSupport(isActive     ? bat
                        : isSelected ? bst
                                     : bt,
                        isActive     ? bas
                        : isSelected ? bss
                                     : bv,
                        bsp, b, s.params, plate, s.kind);
        }
        g.built.push_back(std::move(b));
    }
    g.tips = Mesh(std::move(tips));
    g.stems = Mesh(std::move(stems));
    g.selectedTips = Mesh(std::move(selTips));
    g.selectedStems = Mesh(std::move(selStems));
    g.invalid = Mesh(std::move(invalid));
    g.activeTips = Mesh(std::move(actTips));
    g.activeStems = Mesh(std::move(actStems));
    g.steep = Mesh(std::move(steep));
    return g;
}

Mesh buildRaft(const std::vector<Support>& supports, const std::vector<BuiltSupport>& built,
               const SupportPlate& plate)
{
    std::vector<float> raft;
    if (!plate.raft) {
        return Mesh(std::move(raft));
    }
    Builder br(raft);
    std::vector<Vec2d> centers;
    std::vector<double> radii;
    double baseRadius = 0;
    for (std::size_t k = 0; k < built.size() && k < supports.size(); ++k) {
        const BuiltSupport& b = built[k];
        if (b.problem != SupportProblem::None || b.kind != SupportKind::Column || b.onModel) {
            continue;
        }
        centers.push_back({b.foot.x, b.foot.y});
        radii.push_back(supports[k].params.baseDiameter * 0.5);
        baseRadius = std::max(baseRadius, radii.back());
    }
    // A negative chamfer (undercut) keeps the bottom at least kMinRaftFoot beyond the support bases.
    const double chamfer = plate.raftChamfer >= 0.0
                               ? plate.raftChamfer
                               : std::max(plate.raftChamfer,
                                          std::min(0.0, SupportPlate::kMinRaftFoot - plate.raftMargin));
    if (!plate.raftMerged) {
        // A pad under each base; overlapping pads are joined by the slicer's nonzero winding.
        for (std::size_t i = 0; i < centers.size(); ++i) {
            const std::vector<Vec2d> point{centers[i]};
            const double rTop = radii[i] + plate.raftMargin;
            br.prism(offsetHull(point, rTop + chamfer), 0.0, offsetHull(point, rTop),
                     plate.raftThickness);
        }
    } else if (!centers.empty()) {
        const auto hull = convexHull(centers);
        const double rTop = baseRadius + plate.raftMargin;
        br.prism(offsetHull(hull, rTop + chamfer), 0.0, offsetHull(hull, rTop),
                 plate.raftThickness);
    }
    return Mesh(std::move(raft));
}

std::vector<BracePair> planBraces(const std::vector<Support>& supports, const std::vector<BuiltSupport>& built,
                                  const std::vector<PlacedObject>& objects)
{
    struct Trunk
    {
        std::size_t index;
        Vec2d xy;
        double bottom, top; // braceable part of the trunk
        int links = 0, maxLinks = 0;
    };
    std::vector<Trunk> trunks;
    double cell = 1.0;
    for (std::size_t k = 0; k < built.size() && k < supports.size(); ++k) {
        const BuiltSupport& b = built[k];
        const SupportParams& p = supports[k].params;
        if (b.problem != SupportProblem::None || b.kind != SupportKind::Column || b.onModel ||
            p.braceMaxLinks < 1.0) {
            continue;
        }
        trunks.push_back({k, {b.foot.x, b.foot.y}, b.foot.z + p.baseHeight, b.trunkTop.z, 0,
                          static_cast<int>(std::lround(p.braceMaxLinks))});
        cell = std::max(cell, p.braceMaxDistance);
    }
    std::vector<BracePair> out;
    if (trunks.size() < 2) {
        return out;
    }
    // Uniform grid over the trunk positions; a cell is at least the largest brace distance, so neighbours are
    // in the 3 x 3 cells around a trunk.
    auto key = [cell](Vec2d p) {
        return std::pair<long long, long long>{static_cast<long long>(std::floor(p.x / cell)),
                                               static_cast<long long>(std::floor(p.y / cell))};
    };
    struct PairHash
    {
        std::size_t operator()(const std::pair<long long, long long>& k) const
        {
            return std::hash<long long>()(k.first * 73856093LL ^ k.second * 19349663LL);
        }
    };
    std::unordered_map<std::pair<long long, long long>, std::vector<std::size_t>, PairHash> grid;
    for (std::size_t i = 0; i < trunks.size(); ++i) {
        grid[key(trunks[i].xy)].push_back(i);
    }
    struct Candidate
    {
        double distance;
        SupportId a, b;
        std::size_t i, j;
    };
    std::vector<Candidate> candidates;
    for (std::size_t i = 0; i < trunks.size(); ++i) {
        const auto [cx, cy] = key(trunks[i].xy);
        const SupportParams& pi = supports[trunks[i].index].params;
        for (long long dx = -1; dx <= 1; ++dx) {
            for (long long dy = -1; dy <= 1; ++dy) {
                const auto it = grid.find({cx + dx, cy + dy});
                if (it == grid.end()) {
                    continue;
                }
                for (std::size_t j : it->second) {
                    if (j <= i) {
                        continue;
                    }
                    const SupportParams& pj = supports[trunks[j].index].params;
                    const double d = std::hypot(trunks[i].xy.x - trunks[j].xy.x, trunks[i].xy.y - trunks[j].xy.y);
                    if (d > 1e-6 && d <= std::min(pi.braceMaxDistance, pj.braceMaxDistance)) {
                        SupportId a = supports[trunks[i].index].id, b = supports[trunks[j].index].id;
                        candidates.push_back({d, std::min(a, b), std::max(a, b), i, j});
                    }
                }
            }
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const Candidate& x, const Candidate& y) {
        return std::tie(x.distance, x.a, x.b) < std::tie(y.distance, y.a, y.b);
    });
    // World bounds of the models: diagonals outside them need no ray cast.
    std::vector<std::pair<Vec3d, Vec3d>> boxes;
    for (const PlacedObject& o : objects) {
        if (!o.bvh || !o.object || !o.object->mesh) {
            continue;
        }
        const auto b = o.object->mesh->bounds();
        Vec3d lo{1e300, 1e300, 1e300}, hi{-1e300, -1e300, -1e300};
        for (int k = 0; k < 8; ++k) {
            const Vec3d corner{(k & 1) ? b.max.x : b.min.x, (k & 2) ? b.max.y : b.min.y,
                               (k & 4) ? b.max.z : b.min.z};
            const Vec3d w = o.linear * corner + o.translation;
            lo = {std::min(lo.x, w.x), std::min(lo.y, w.y), std::min(lo.z, w.z)};
            hi = {std::max(hi.x, w.x), std::max(hi.y, w.y), std::max(hi.z, w.z)};
        }
        boxes.push_back({lo, hi});
    }
    const auto nearModel = [&](Vec3d a, Vec3d b) {
        for (const auto& [lo, hi] : boxes) {
            if (std::max(a.x, b.x) >= lo.x && std::min(a.x, b.x) <= hi.x && std::max(a.y, b.y) >= lo.y &&
                std::min(a.y, b.y) <= hi.y && std::max(a.z, b.z) >= lo.z && std::min(a.z, b.z) <= hi.z) {
                return true;
            }
        }
        return false;
    };
    for (const Candidate& c : candidates) {
        Trunk& ti = trunks[c.i];
        Trunk& tj = trunks[c.j];
        if (ti.links >= ti.maxLinks || tj.links >= tj.maxLinks) {
            continue;
        }
        const SupportParams& pi = supports[ti.index].params;
        const SupportParams& pj = supports[tj.index].params;
        const double diameter = std::min(pi.braceDiameter, pj.braceDiameter);
        const double maxBay = std::min(pi.braceMaxUnbraced, pj.braceMaxUnbraced);
        const double lo = std::max(ti.bottom, tj.bottom);
        const double hi = std::min(ti.top, tj.top) - diameter;
        const double span = hi - lo;
        if (span <= maxBay) {
            continue; // short trunks: no braces, no link used
        }
        int bays = static_cast<int>(std::ceil(span / maxBay - 1e-9));
        // Diagonals no flatter than the smaller maximum angle: taller bays when needed (the angle wins over the
        // unbraced length); a pair whose whole span is too short for one bay is not braced.
        const double maxAngle = std::min(pi.braceMaxAngle, pj.braceMaxAngle) * std::numbers::pi / 180.0;
        const double minBay = c.distance / std::tan(maxAngle);
        if (span / bays < minBay - 1e-9) {
            bays = static_cast<int>(std::floor(span / minBay + 1e-9));
            if (bays < 1) {
                continue;
            }
        }
        const double h = span / bays;
        BracePair pair{c.a, c.b, bays, diameter * 0.5, {}};
        for (int k = 0; k < bays; ++k) {
            const double z0 = lo + h * k, z1 = z0 + h;
            for (const auto& [p0, p1] : {std::pair<Vec3d, Vec3d>{{ti.xy.x, ti.xy.y, z0}, {tj.xy.x, tj.xy.y, z1}},
                                         std::pair<Vec3d, Vec3d>{{tj.xy.x, tj.xy.y, z0}, {ti.xy.x, ti.xy.y, z1}}}) {
                const Vec3d span3 = p1 - p0;
                const double len = length(span3);
                if (!nearModel(p0, p1)) {
                    pair.diagonals.push_back({p0, p1});
                    continue;
                }
                if (const auto hit = castRay(objects, p0, span3 * (1.0 / len)); hit && hit->t < len) {
                    continue; // would pass through a model
                }
                pair.diagonals.push_back({p0, p1});
            }
        }
        if (!pair.diagonals.empty()) {
            ++ti.links;
            ++tj.links;
            out.push_back(std::move(pair));
        }
    }
    return out;
}

Mesh buildBraces(const std::vector<Support>& supports, const std::vector<BuiltSupport>& built,
                 const std::vector<PlacedObject>& objects)
{
    const auto plan = planBraces(supports, built, objects);
    std::size_t diagonals = 0;
    for (const BracePair& pair : plan) {
        diagonals += pair.diagonals.size();
    }
    std::vector<float> out;
    out.reserve(diagonals * 8 * 4 * 9); // 8 sides, 4 triangles each
    Builder builder(out);
    for (const BracePair& pair : plan) {
        for (const auto& [p0, p1] : pair.diagonals) {
            builder.cylinder8(p0, p1, pair.radius);
        }
    }
    return Mesh(std::move(out));
}

SupportGeometry buildSupportGeometry(const PlacedObject& self, const std::vector<PlacedObject>& objects,
                                     const SupportPlate& plate, const std::vector<SupportId>& selectedIds,
                                     SupportId activeId)
{
    if (!self.object || !self.object->supports || self.object->supports->supports.empty()) {
        return {};
    }
    const auto& supports = self.object->supports->supports;
    SupportGeometry g = buildSupportChunk(self, objects, plate, 0, supports.size(), selectedIds, activeId);
    g.raft = buildRaft(supports, g.built, plate);
    g.braces = buildBraces(supports, g.built, objects);
    return g;
}

Mesh SupportGeometry::validMesh() const
{
    std::vector<float> all;
    for (const Mesh* m :
         {&tips, &stems, &raft, &braces, &selectedTips, &selectedStems, &activeTips, &activeStems, &steep}) {
        all.insert(all.end(), m->positions().begin(), m->positions().end());
    }
    return Mesh(std::move(all));
}

Mesh buildTipPreview(Vec3d contact, Vec3d normal, const SupportParams& params)
{
    std::vector<float> out;
    Builder b(out);
    const Vec3d end = contact + normalize(normal) * params.tipLength;
    b.frustum(contact - normalize(normal) * params.penetration, params.contactDiameter * 0.5, end,
              params.stemDiameter * 0.5);
    b.sphere(end, params.stemDiameter * 0.5);
    return Mesh(std::move(out));
}

Mesh buildBranchPreview(Vec3d contact, Vec3d normal, Vec3d node, const SupportParams& params)
{
    std::vector<float> out;
    Builder b(out);
    const Vec3d n = normalize(normal);
    const Vec3d end = contact + n * params.tipLength;
    const double r = params.branchDiameter * 0.5;
    b.frustum(contact - n * params.penetration, params.contactDiameter * 0.5, end, r);
    b.sphere(end, r);
    b.frustum(end, r, node, r);
    return Mesh(std::move(out));
}

Mesh buildCylinders(const std::vector<std::tuple<Vec3d, Vec3d, double>>& cylinders)
{
    std::vector<float> out;
    Builder b(out);
    for (const auto& [p0, p1, r] : cylinders) {
        b.frustum(p0, r, p1, r);
    }
    return Mesh(std::move(out));
}

std::optional<double> rayCapsule(Vec3d a, Vec3d b, double r, Vec3d origin, Vec3d dir)
{
    dir = normalize(dir);
    // Closest approach between the ray and segment [a, b]; hit when nearer than r.
    {
        const Vec3d u = b - a;
        const Vec3d w0 = origin - a;
        const double aa = dot(u, u), bb = dot(u, dir), dd = dot(u, w0), ee = dot(dir, w0);
        const double denom = aa - bb * bb;
        double sc = denom > 1e-12 ? std::clamp((dd - bb * ee) / denom, 0.0, 1.0) : 0.0;
        double tc = bb * sc - ee;
        if (tc < 0) {
            tc = 0;
            sc = aa > 1e-12 ? std::clamp(dd / aa, 0.0, 1.0) : 0.0;
        }
        const Vec3d diff = (origin + dir * tc) - (a + u * sc);
        const double dist2 = dot(diff, diff);
        if (dist2 > r * r) {
            return std::nullopt;
        }
        return std::max(0.0, tc - std::sqrt(r * r - dist2));
    }
}

std::optional<SupportPick> pickSupport(const std::vector<BuiltSupport>& built, Vec3d origin, Vec3d dir)
{
    dir = normalize(dir);
    std::optional<SupportPick> best;
    auto capsule = [&](Vec3d a, Vec3d b, double r) { return rayCapsule(a, b, r, origin, dir); };
    using Part = SupportPick::Part;
    for (const BuiltSupport& s : built) {
        const double r = std::max(s.stemRadius * 1.3, 0.5);
        const double rb = std::max(s.branchRadius * 1.3, 0.4);
        std::optional<SupportPick> pick;
        auto take = [&](std::optional<double> c, Part part, int branch) {
            if (c && (!pick || *c < pick->t)) {
                pick = SupportPick{s.id, *c, part, branch};
            }
        };
        take(capsule(s.contactA, s.tipA, r), Part::Tip, -1);
        if (s.kind == SupportKind::Bridge) {
            take(capsule(s.tipA, s.tipB, r), Part::Trunk, -1);
            take(capsule(s.tipB, s.contactB, r), Part::Tip, -2);
        } else {
            for (std::size_t i = 0; i < s.branches.size(); ++i) {
                const auto& b = s.branches[i];
                take(capsule(b.contact, b.end, rb), Part::Tip, static_cast<int>(i));
                take(capsule(b.end, b.node, rb), Part::Branch, static_cast<int>(i));
            }
            if (s.onModel) {
                take(capsule(s.trunkTop, s.tipB, r), Part::Trunk, -1);
                take(capsule(s.tipB, s.contactB, r), Part::Trunk, -1);
            } else if (s.problem == SupportProblem::None) {
                take(capsule(s.trunkTop, s.foot, r), Part::Trunk, -1);
            }
        }
        if (pick && (!best || pick->t < best->t)) {
            best = pick;
        }
    }
    return best;
}

} // namespace resintinker::core
