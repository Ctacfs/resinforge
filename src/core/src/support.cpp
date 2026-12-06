#include "resinforge/core/support.hpp"

#include "resinforge/core/bvh.hpp"
#include "resinforge/core/scene.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace resinforge::core {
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

void emitSupport(Builder& tips, Builder& b, const BuiltSupport& s, const SupportParams& p,
                 const SupportPlate& plate, SupportKind kind)
{
    const double rs = s.stemRadius;
    const double rc = s.contactRadius;
    auto tip = [&](Vec3d contact, Vec3d end) {
        const Vec3d d = normalize(end - contact);
        tips.frustum(contact - d * p.penetration, rc, end, rs);
        tips.sphere(end, rs);
    };
    tip(s.contactA, s.tipA);
    if (kind == SupportKind::Bridge) {
        tip(s.contactB, s.tipB);
        b.frustum(s.tipA, rs, s.tipB, rs);
        return;
    }
    if (s.onModel) {
        b.frustum(s.tipA, rs, s.tipB, rs);
        tip(s.contactB, s.tipB);
        return;
    }
    const double raftTop = plate.raftTop();
    const Vec3d bottom{s.foot.x, s.foot.y, raftTop - (plate.raft ? kBaseOverlap : 0.0)};
    b.frustum(bottom, rs, s.tipA, rs);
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
    return {};
}

const std::vector<SupportField>& supportFields()
{
    static const std::vector<SupportField> fields{
        {"contactDiameter", "Contact diameter", SupportParams::kMinDiameter, 5.0, 0.05,
         &SupportParams::contactDiameter},
        {"penetration", "Penetration", 0.0, 5.0, 0.05, &SupportParams::penetration},
        {"tipLength", "Tip length", 0.1, SupportParams::kMaxLength, 0.1, &SupportParams::tipLength},
        {"stemDiameter", "Stem diameter", SupportParams::kMinDiameter, SupportParams::kMaxDiameter, 0.1,
         &SupportParams::stemDiameter},
        {"baseDiameter", "Base diameter", SupportParams::kMinDiameter, SupportParams::kMaxDiameter, 0.1,
         &SupportParams::baseDiameter},
        {"baseHeight", "Base height", 0.0, SupportParams::kMaxLength, 0.1, &SupportParams::baseHeight},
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
SupportProfile makeProfile(const char* name, double contact, double stem, double base)
{
    SupportProfile p;
    p.name = name;
    p.params.contactDiameter = contact;
    p.params.stemDiameter = stem;
    p.params.baseDiameter = base;
    return p;
}
} // namespace

SupportProfile lightSupports()
{
    return makeProfile("Light", 0.25, 0.8, 2.4);
}
SupportProfile mediumSupports()
{
    return makeProfile("Medium", 0.35, 1.0, 3.0);
}
SupportProfile heavySupports()
{
    return makeProfile("Heavy", 0.5, 1.4, 4.0);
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
    c(raftChamfer, 0.0, 10.0);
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
    }
    return {};
}

std::optional<SurfaceHit> castRay(const std::vector<PlacedObject>& objects, Vec3d origin, Vec3d dir)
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
        const auto hit = o.bvh->intersect(toF(lo), toF(ld), 1e-5f, tMax);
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
    if (na.z > kMaxColumnNormalZ) {
        out.problem = SupportProblem::FacesUp;
        return out;
    }
    if (out.tipA.z < raftTop + s.params.baseHeight) {
        out.problem = SupportProblem::BelowRaft;
        return out;
    }
    const double drop = out.tipA.z - raftTop;
    if (const auto hit = castRay(objects, out.tipA, {0, 0, -1}); hit && hit->t < drop) {
        out.onModel = true;
        out.contactB = hit->world;
        const double gap = out.tipA.z - hit->world.z;
        out.tipB = hit->world + kUp * std::min(s.params.tipLength, gap * 0.5);
        return out;
    }
    out.foot = {out.tipA.x, out.tipA.y, raftTop};
    return out;
}

SupportGeometry buildSupportGeometry(const PlacedObject& self, const std::vector<PlacedObject>& objects,
                                     const SupportPlate& plate, const std::vector<SupportId>& selectedIds)
{
    SupportGeometry g;
    if (!self.object || !self.object->supports || self.object->supports->supports.empty()) {
        return g;
    }
    std::vector<float> tips, stems, raft, invalid, selTips, selStems;
    tips.reserve(self.object->supports->supports.size() * 100 * 9);  // 96 triangles per column tip end
    stems.reserve(self.object->supports->supports.size() * 100 * 9); // 96 per stem with base
    Builder bt(tips), bv(stems), br(raft), bi(invalid), bst(selTips), bss(selStems);
    std::vector<Vec2d> footprintCenters;
    std::vector<double> footprintRadii;
    double baseRadius = 0;
    for (const Support& s : self.object->supports->supports) {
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
        } else {
            const bool isSelected =
                std::find(selectedIds.begin(), selectedIds.end(), s.id) != selectedIds.end();
            emitSupport(isSelected ? bst : bt, isSelected ? bss : bv, b, s.params, plate, s.kind);
            if (s.kind == SupportKind::Column && !b.onModel) {
                footprintCenters.push_back({b.foot.x, b.foot.y});
                footprintRadii.push_back(s.params.baseDiameter * 0.5);
                baseRadius = std::max(baseRadius, s.params.baseDiameter * 0.5);
            }
        }
        g.built.push_back(b);
    }
    if (plate.raft && !plate.raftMerged) {
        // A pad under each base; overlapping pads are joined by the slicer's nonzero winding.
        for (std::size_t i = 0; i < footprintCenters.size(); ++i) {
            const std::vector<Vec2d> point{footprintCenters[i]};
            const double rTop = footprintRadii[i] + plate.raftMargin;
            br.prism(offsetHull(point, rTop + plate.raftChamfer), 0.0, offsetHull(point, rTop),
                     plate.raftThickness);
        }
    } else if (plate.raft && !footprintCenters.empty()) {
        const auto hull = convexHull(footprintCenters);
        const double rTop = baseRadius + plate.raftMargin;
        br.prism(offsetHull(hull, rTop + plate.raftChamfer), 0.0, offsetHull(hull, rTop),
                 plate.raftThickness);
    }
    g.tips = Mesh(std::move(tips));
    g.stems = Mesh(std::move(stems));
    g.raft = Mesh(std::move(raft));
    g.selectedTips = Mesh(std::move(selTips));
    g.selectedStems = Mesh(std::move(selStems));
    g.invalid = Mesh(std::move(invalid));
    return g;
}

Mesh SupportGeometry::validMesh() const
{
    std::vector<float> all;
    for (const Mesh* m : {&tips, &stems, &raft, &selectedTips, &selectedStems}) {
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

std::optional<SupportPick> pickSupport(const std::vector<BuiltSupport>& built, Vec3d origin, Vec3d dir)
{
    dir = normalize(dir);
    std::optional<SupportPick> best;
    // Closest approach between the ray and segment [a, b]; hit when nearer than r.
    auto capsule = [&](Vec3d a, Vec3d b, double r) -> std::optional<double> {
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
    };
    for (const BuiltSupport& s : built) {
        const double r = std::max(s.stemRadius * 1.3, 0.5);
        std::optional<double> t = capsule(s.contactA, s.tipA, r);
        auto take = [&](std::optional<double> c) {
            if (c && (!t || *c < *t)) {
                t = c;
            }
        };
        if (s.kind == SupportKind::Bridge || s.onModel) {
            take(capsule(s.tipA, s.tipB, r));
            take(capsule(s.tipB, s.contactB, r));
        } else if (s.problem == SupportProblem::None) {
            take(capsule(s.tipA, s.foot, r));
        }
        if (t && (!best || *t < best->t)) {
            best = SupportPick{s.id, *t};
        }
    }
    return best;
}

} // namespace resinforge::core
