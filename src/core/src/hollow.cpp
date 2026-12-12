#include "resintinker/core/hollow.hpp"

#include "resintinker/core/bvh.hpp"

#include <algorithm>
#include <atomic>
#include <barrier>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <numbers>
#include <numeric>
#include <thread>

namespace resintinker::core {

const DrainHole* HollowState::find(HoleId id) const
{
    const auto it = std::find_if(holes.begin(), holes.end(), [id](const DrainHole& h) { return h.id == id; });
    return it == holes.end() ? nullptr : &*it;
}

std::string HollowState::validate() const
{
    auto finite = [](double v) { return std::isfinite(v); };
    if (!finite(wall) || wall < kMinWall - 1e-9 || wall > kMaxWall + 1e-9) {
        return "wall thickness out of range";
    }
    if (auto e = infill.validate(); !e.empty()) {
        return e;
    }
    for (const DrainHole& h : holes) {
        if (!finite(h.diameter) || h.diameter < kMinDiameter - 1e-9 || h.diameter > kMaxDiameter + 1e-9) {
            return "hole diameter out of range";
        }
        if (!finite(h.depth) || h.depth < kMinDepth - 1e-9 || h.depth > kMaxDepth + 1e-9) {
            return "hole depth out of range";
        }
        if (!finite(h.offset) || std::abs(h.offset) > kMaxOffset + 1e-9) {
            return "hole offset out of range";
        }
        if (length(h.at.normal) < 1e-12) {
            return "hole normal is zero";
        }
        if (h.axis && (!finite(h.axis->x) || !finite(h.axis->y) || !finite(h.axis->z) ||
                       length(*h.axis) < 1e-12 || dot(*h.axis, h.at.normal) < 0)) {
            return "hole axis is invalid";
        }
        for (const SupportTip& c : h.channels) {
            if (length(c.normal) < 1e-12) {
                return "channel normal is zero";
            }
        }
    }
    return {};
}

std::string InfillSettings::validate() const
{
    if (!std::isfinite(cellMm) || cellMm < kMinCell - 1e-9 || cellMm > kMaxCell + 1e-9) {
        return "infill cell size out of range";
    }
    if (!std::isfinite(strutMm) || strutMm < kMinStrut - 1e-9 || strutMm > kMaxStrut + 1e-9) {
        return "infill strut diameter out of range";
    }
    if (strutMm >= cellMm * 0.5) {
        return "infill struts must be thinner than half the cell size";
    }
    return {};
}

double infillFillShare(const InfillSettings& infill)
{
    const double r = infill.strutMm * 0.5, s = infill.cellMm;
    // Per cell: one pillar of length s, and with braces four diagonals of length s·√2 (two per owned face).
    const double length = s * (1.0 + (infill.braces ? 4.0 * std::sqrt(2.0) : 0.0));
    return std::clamp(3.14159265358979323846 * r * r * length / (s * s * s), 0.0, 1.0);
}

bool insideLattice(const InfillLattice& L, Vec3d p, double extra)
{
    const double s = L.cellMm, r = L.radiusMm + extra;
    auto m = [s](double t) { return t - s * std::round(t / s); };
    const double u = p.x - L.anchor.x, v = p.y - L.anchor.y, w = p.z - L.anchor.z;
    const double mu = m(u), mv = m(v);
    if (mu * mu + mv * mv <= r * r) {
        return true;
    }
    if (!L.braces) {
        return false;
    }
    // Distance to a 45° line in the plane v ≡ 0 (or u ≡ 0) is |m(u ∓ w)| / √2; the strut is a cylinder around
    // it.
    const double r2 = r * r;
    auto brace = [&](double across, double along) {
        if (across * across > r2) {
            return false;
        }
        const double a = m(along - w), b = m(along + w);
        return across * across + 0.5 * std::min(a * a, b * b) <= r2;
    };
    return brace(mv, u) || brace(mu, v);
}

void latticeRow(const InfillLattice& L, double y, double z, double x0, double dx, int n, std::uint8_t* out,
                double extra)
{
    const double s = L.cellMm, r = L.radiusMm + extra, r2 = r * r;
    auto m = [s](double t) { return t - s * std::round(t / s); };
    const double v = y - L.anchor.y, w = z - L.anchor.z, mv = m(v);
    // Intervals [A.x + offset + k·s − half, … + half] along x.
    auto fill = [&](double offset, double half) {
        const double c0 = L.anchor.x + offset, xa = x0, xb = x0 + n * dx;
        const long long ka = (long long)std::floor((xa - c0 - half) / s),
                        kb = (long long)std::ceil((xb - c0 + half) / s);
        for (long long k = ka; k <= kb; ++k) {
            const double c = c0 + double(k) * s;
            const int ia = std::max(0, int(std::ceil((c - half - x0) / dx - 0.5)));
            const int ib = std::min(n - 1, int(std::floor((c + half - x0) / dx - 0.5)));
            if (ib >= ia) {
                std::memset(out + ia, 1, std::size_t(ib - ia + 1));
            }
        }
    };
    if (mv * mv <= r2) {
        fill(0.0, std::sqrt(r2 - mv * mv)); // pillars
        if (L.braces) {
            const double half = std::sqrt(2.0 * (r2 - mv * mv)); // braces in the plane v ≡ 0
            fill(w, half);
            fill(-w, half);
        }
    }
    if (L.braces) {
        const double a = m(v - w), b = m(v + w),
                     q = 0.5 * std::min(a * a, b * b); // braces in the planes u ≡ 0
        if (q <= r2) {
            fill(0.0, std::sqrt(r2 - q));
        }
    }
}

void holeFrame(const DrainHole& hole, const Mat3d& linear, const Vec3d& translation, Vec3d& contact,
               Vec3d& axis)
{
    contact = linear * hole.at.point + translation;
    axis = hole.axis ? normalize(linear * *hole.axis)
                     : normalize(linear.inverse().transposed() * hole.at.normal);
}

double holeTailLength(const DrainHole& hole)
{
    return std::max(4.0, hole.diameter * 1.5);
}

Vec3d holeHandle(const DrainHole& hole, const Mat3d& linear, const Vec3d& translation)
{
    Vec3d c, n;
    holeFrame(hole, linear, translation, c, n);
    return c + n * (HollowState::kOutside + holeTailLength(hole));
}

Vec3d clampTilt(Vec3d dir, Vec3d normal, double maxDeg)
{
    dir = normalize(dir);
    normal = normalize(normal);
    const double maxRad = maxDeg * kPiD / 180.0;
    const double c = dot(dir, normal);
    if (c >= std::cos(maxRad)) {
        return dir;
    }
    Vec3d perp = dir - normal * c;
    if (length(perp) < 1e-9) { // opposite to the normal: any side
        perp = cross(normal, std::abs(normal.z) < 0.9 ? Vec3d{0, 0, 1} : Vec3d{1, 0, 0});
    }
    perp = normalize(perp);
    return normalize(normal * std::cos(maxRad) + perp * std::sin(maxRad));
}

std::vector<HoleCylinder> holeCylinders(const DrainHole& hole, const Mat3d& linear, const Vec3d& translation)
{
    std::vector<HoleCylinder> out;
    const Mat3d normalMatrix = linear.inverse().transposed();
    auto world = [&](const SupportTip& t, Vec3d& p, Vec3d& n) {
        p = linear * t.point + translation;
        n = normalize(normalMatrix * t.normal);
    };
    Vec3d c, n;
    holeFrame(hole, linear, translation, c, n);
    const double r = hole.diameter * 0.5;
    const Vec3d inner = c - n * hole.depth;
    out.push_back({c + n * HollowState::kOutside, inner, r});
    for (const SupportTip& e : hole.channels) {
        Vec3d ep, en;
        world(e, ep, en);
        out.push_back({ep + en * HollowState::kOutside, c, r}); // from the hole's mouth (contact point)
    }
    return out;
}

HoleDepth resolveHoleDepth(const DrainHole& hole, const Bvh& bvh, const Mat3d& linear,
                           std::optional<double> wall)
{
    constexpr double kMax = HollowState::kMaxDepth;
    Vec3d c, n;
    holeFrame(hole, linear, {}, c, n);
    const Mat3d inv = linear.inverse();
    const Vec3d in = n * -1.0;
    const Vec3d dm = inv * in; // mesh direction; the ray parameter is world mm
    const Vec3 dir{float(dm.x), float(dm.y), float(dm.z)};
    // Disc basis.
    const Vec3d helper = std::abs(n.z) < 0.9 ? Vec3d{0, 0, 1} : Vec3d{1, 0, 0};
    const Vec3d u = normalize(cross(n, helper)), v = cross(n, u);
    const double r = hole.diameter * 0.5;
    // World distance bound -> mesh distance bound (Frobenius norm >= the largest singular value).
    double invNorm = 0;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            invNorm += inv.m[i][j] * inv.m[i][j];
        }
    }
    invNorm = std::sqrt(invNorm);

    double touch = std::numeric_limits<double>::infinity();
    std::vector<Vec3d> samples{c};
    for (int ring = 1; ring <= 2; ++ring) {
        for (int k = 0; k < 8; ++k) {
            const double a = k * (std::numbers::pi / 4) + (ring == 1 ? std::numbers::pi / 8 : 0.0);
            samples.push_back(c + u * (r * ring * 0.5 * std::cos(a)) + v * (r * ring * 0.5 * std::sin(a)));
        }
    }
    for (const Vec3d& q : samples) {
        const Vec3d pm = inv * q;
        const Vec3 o{float(pm.x), float(pm.y), float(pm.z)};
        // Walk the hits: the first one leaving solid material ends the search; an entry first means the
        // sample starts outside (the cavity march starts there).
        double entry = 0, exit = kMax + 1e-3;
        float tMin = 1e-3f;
        bool first = true, anyHit = false;
        while (true) {
            const auto hit = bvh.intersect(o, dir, tMin, float(std::min(touch, kMax + 1e-3)));
            if (!hit) {
                break;
            }
            anyHit = true;
            if (dot(hit->normal, dir) > 0.0f) {
                exit = hit->t;
                break;
            }
            if (first) {
                entry = hit->t;
            }
            first = false;
            tMin = hit->t + 1e-3f;
        }
        touch = std::min(touch, exit);
        if (wall && *wall > 0 && anyHit) {
            // Hollow cavity: inside the material, farther than the wall from the surface. The distance is
            // 1-Lipschitz, so stepping by (wall - distance) never skips the cavity boundary.
            const float bound = float(*wall * invNorm) + 1e-3f;
            double t = entry + 1e-3;
            while (t < std::min(touch, exit)) {
                const Vec3d p = q + in * t;
                const Vec3d mp = inv * p;
                const auto cp = bvh.closestPoint({float(mp.x), float(mp.y), float(mp.z)}, bound);
                double d = std::numeric_limits<double>::infinity();
                if (cp) {
                    d = length(linear * (Vec3d{cp->x, cp->y, cp->z} - mp));
                }
                if (d > *wall) {
                    touch = std::min(touch, t);
                    break;
                }
                t += std::max(0.05, *wall - d);
            }
        }
    }
    HoleDepth out;
    if (!(touch <= kMax)) {
        out.depth = kMax;
        out.found = false;
        return out;
    }
    out.depth = std::clamp(touch + hole.offset, HollowState::kMinDepth, kMax);
    return out;
}

HollowState resolveHoles(const HollowState& state, const Bvh& bvh, const Mat3d& linear,
                         std::vector<HoleId>* notFound)
{
    HollowState out = state;
    const std::optional<double> wall = state.enabled ? std::optional<double>(state.wall) : std::nullopt;
    for (DrainHole& h : out.holes) {
        if (!h.through) {
            continue;
        }
        const HoleDepth d = resolveHoleDepth(h, bvh, linear, wall);
        h.depth = d.depth;
        if (!d.found && notFound) {
            notFound->push_back(h.id);
        }
    }
    return out;
}

std::vector<HoleCylinder> holeCylinders(const HollowState& state, const Mat3d& linear,
                                        const Vec3d& translation)
{
    std::vector<HoleCylinder> out;
    for (const DrainHole& h : state.holes) {
        const auto c = holeCylinders(h, linear, translation);
        out.insert(out.end(), c.begin(), c.end());
    }
    return out;
}

bool patchInsideHoles(const std::vector<HoleCylinder>& holes, Vec3d point, Vec3d normal, double radius)
{
    if (holes.empty()) {
        return false;
    }
    normal = normalize(normal);
    const Vec3d u = normalize(cross(normal, std::abs(normal.z) < 0.9 ? Vec3d{0, 0, 1} : Vec3d{1, 0, 0}));
    const Vec3d v = cross(normal, u);
    auto covered = [&](Vec3d p) {
        return std::any_of(holes.begin(), holes.end(),
                           [&](const HoleCylinder& c) { return insideCylinder(c, p); });
    };
    if (!covered(point)) {
        return false;
    }
    constexpr int kSamples = 12;
    for (int k = 0; k < kSamples; ++k) {
        const double a = 2.0 * kPiD * k / kSamples;
        if (!covered(point + (u * std::cos(a) + v * std::sin(a)) * radius)) {
            return false;
        }
    }
    return true;
}

bool insideCylinder(const HoleCylinder& c, Vec3d p)
{
    const Vec3d d = c.b - c.a;
    const double len2 = dot(d, d);
    if (len2 < 1e-18) {
        return false;
    }
    const double t = dot(p - c.a, d) / len2;
    if (t < 0 || t > 1) {
        return false;
    }
    const Vec3d q = c.a + d * t;
    const Vec3d off = p - q;
    return dot(off, off) <= c.radius * c.radius;
}

namespace {

constexpr float kInf = 1e30f;

// Squared Euclidean distance transform along one line (Felzenszwalb & Huttenlocher): f = 0 at sources, kInf
// elsewhere (or any squared distance), samples spaced `s` apart. Scratch v (n ints) and z (n + 1 floats).
void edt1d(const float* f, int n, float s, float* d, int* v, float* z)
{
    const float inv2s2 = 1.0f / (2.0f * s * s);
    int k = -1;
    for (int q = 0; q < n; ++q) {
        if (f[q] >= kInf) {
            continue;
        }
        const float qs = float(q) * s;
        const float fq = f[q] + qs * qs;
        float sx = -kInf;
        while (k >= 0) {
            const int p = v[k];
            const float ps = float(p) * s;
            sx = (fq - (f[p] + ps * ps)) * inv2s2 * s / float(q - p);
            if (sx <= z[k]) {
                --k;
            } else {
                break;
            }
        }
        ++k;
        v[k] = q;
        z[k] = k == 0 ? -kInf : sx;
    }
    if (k < 0) {
        std::fill(d, d + n, kInf);
        return;
    }
    int j = 0;
    for (int q = 0; q < n; ++q) {
        const float x = float(q) * s;
        while (j < k && z[j + 1] < x) {
            ++j;
        }
        const float dx = x - float(v[j]) * s;
        d[q] = dx * dx + f[v[j]];
    }
}

void parallelFor(int n, int threads, const std::function<void(int item, int thread)>& fn)
{
    if (n <= 0) {
        return;
    }
    threads = std::clamp(threads, 1, n);
    if (threads == 1) {
        for (int i = 0; i < n; ++i) {
            fn(i, 0);
        }
        return;
    }
    std::atomic<int> next{0};
    std::vector<std::jthread> pool;
    for (int t = 0; t < threads; ++t) {
        pool.emplace_back([&, t] {
            for (int i = next.fetch_add(1); i < n; i = next.fetch_add(1)) {
                fn(i, t);
            }
        });
    }
}

// Decodes the region [x0, x0 + w) × [y0, y0 + h) of a layer into `out` (w × h, row-major).
void decodeRegion(const LayerImage& img, int x0, int y0, int w, int h, std::uint8_t* out)
{
    std::memset(out, 0, std::size_t(w) * std::size_t(h));
    const std::uint64_t width = std::uint64_t(img.width());
    std::uint64_t pos = 0;
    for (const LayerRun& r : img.runs()) {
        const std::uint64_t end = pos + r.length;
        if (r.value != 0) {
            std::uint64_t p = pos;
            while (p < end) {
                const int y = int(p / width);
                const std::uint64_t rowEnd = std::min<std::uint64_t>(end, (std::uint64_t(y) + 1) * width);
                if (y >= y0 && y < y0 + h) {
                    const int xa = std::max(int(p % width), x0);
                    const int xb = std::min(int(rowEnd - std::uint64_t(y) * width), x0 + w);
                    if (xb > xa) {
                        std::memset(out + std::size_t(y - y0) * std::size_t(w) + std::size_t(xa - x0),
                                    r.value, std::size_t(xb - xa));
                    }
                }
                p = rowEnd;
            }
        }
        pos = end;
    }
}

struct UnionFind
{
    std::vector<std::uint32_t> parent;
    std::vector<std::uint8_t> outside;
    std::vector<double> count, sx, sy, sz;

    std::uint32_t make()
    {
        const auto id = std::uint32_t(parent.size());
        parent.push_back(id);
        outside.push_back(0);
        count.push_back(0);
        sx.push_back(0);
        sy.push_back(0);
        sz.push_back(0);
        return id;
    }
    std::uint32_t find(std::uint32_t a)
    {
        while (parent[a] != a) {
            parent[a] = parent[parent[a]];
            a = parent[a];
        }
        return a;
    }
    void unite(std::uint32_t a, std::uint32_t b)
    {
        a = find(a);
        b = find(b);
        if (a == b) {
            return;
        }
        if (a > b) {
            std::swap(a, b);
        }
        parent[b] = a;
        outside[a] |= outside[b];
        count[a] += count[b];
        sx[a] += sx[b];
        sy[a] += sy[b];
        sz[a] += sz[b];
    }
};

struct Run
{
    int a, b; // [a, b) in grid cells
    std::uint32_t label;
};

} // namespace

bool cutHoles(std::vector<LayerImage>& layers, const HollowLayerParams& P, std::stop_token stop)
{
    if (P.holes.empty() || P.pixelWidthMm <= 0 || P.pixelDepthMm <= 0 || P.layerHeightMm <= 0) {
        return true;
    }
    const double pw = P.pixelWidthMm, pd = P.pixelDepthMm, lh = P.layerHeightMm;
    std::atomic<bool> stopped{false};
    const int threads = P.threads > 0 ? P.threads : int(std::max(1u, std::thread::hardware_concurrency()));
    parallelFor(int(layers.size()), threads, [&](int l, int) {
        if (stopped.load(std::memory_order_relaxed)) {
            return;
        }
        if (stop.stop_requested()) {
            stopped = true;
            return;
        }
        LayerImage& src = layers[std::size_t(l)];
        if (src.empty()) {
            return;
        }
        const double zMm = (l + 0.5) * lh;
        const bool holed = std::any_of(P.holes.begin(), P.holes.end(), [&](const HoleCylinder& c) {
            return zMm >= std::min(c.a.z, c.b.z) - c.radius && zMm <= std::max(c.a.z, c.b.z) + c.radius;
        });
        if (!holed) {
            return;
        }
        const int x0 = src.minX(), y0 = src.minY();
        const int w = src.maxX() - x0 + 1, h = src.maxY() - y0 + 1;
        std::vector<std::uint8_t> region(std::size_t(w) * std::size_t(h));
        decodeRegion(src, x0, y0, w, h, region.data());
        bool changed = false;
        for (const HoleCylinder& c : P.holes) {
            const double r = c.radius;
            if (zMm < std::min(c.a.z, c.b.z) - r || zMm > std::max(c.a.z, c.b.z) + r) {
                continue;
            }
            const int xa = std::max(x0, int(std::floor((std::min(c.a.x, c.b.x) - r + P.originX) / pw)));
            const int xb = std::min(x0 + w - 1, int(std::ceil((std::max(c.a.x, c.b.x) + r + P.originX) / pw)));
            const int ya = std::max(y0, int(std::floor((std::min(c.a.y, c.b.y) - r + P.originY) / pd)));
            const int yb = std::min(y0 + h - 1, int(std::ceil((std::max(c.a.y, c.b.y) + r + P.originY) / pd)));
            for (int y = ya; y <= yb; ++y) {
                std::uint8_t* row = region.data() + std::size_t(y - y0) * std::size_t(w);
                const double wy = (y + 0.5) * pd - P.originY;
                for (int x = xa; x <= xb; ++x) {
                    if (row[x - x0] != 0 && insideCylinder(c, {(x + 0.5) * pw - P.originX, wy, zMm})) {
                        row[x - x0] = 0;
                        changed = true;
                    }
                }
            }
        }
        if (!changed) {
            return;
        }
        LayerImage out(src.width(), src.height());
        std::vector<std::uint8_t> full(std::size_t(src.width()), 0);
        out.appendDarkRows(y0);
        for (int y = 0; y < h; ++y) {
            std::memcpy(full.data() + x0, region.data() + std::size_t(y) * std::size_t(w), std::size_t(w));
            out.appendRow(full, x0, x0 + w);
        }
        out.appendDarkRows(src.height() - y0 - h);
        out.shrink();
        src = std::move(out);
    });
    return !stopped && !stop.stop_requested();
}

std::optional<HollowLayerResult> hollowLayers(std::vector<LayerImage>& layers, const HollowLayerParams& P,
                                              std::stop_token stop)
{
    HollowLayerResult result;
    const int threads = P.threads > 0 ? P.threads : int(std::max(1u, std::thread::hardware_concurrency()));
    // Bounding box of the lit pixels over all layers.
    int lo = -1, hi = -1, minX = 1 << 30, minY = 1 << 30, maxX = -1, maxY = -1;
    for (int i = 0; i < int(layers.size()); ++i) {
        const LayerImage& l = layers[std::size_t(i)];
        if (l.empty()) {
            continue;
        }
        if (lo < 0) {
            lo = i;
        }
        hi = i;
        minX = std::min(minX, l.minX());
        minY = std::min(minY, l.minY());
        maxX = std::max(maxX, l.maxX());
        maxY = std::max(maxY, l.maxY());
    }
    if (lo < 0 || P.pixelWidthMm <= 0 || P.pixelDepthMm <= 0 || P.layerHeightMm <= 0) {
        return result;
    }
    const bool onPlate = lo == 0;
    const double pw = P.pixelWidthMm, pd = P.pixelDepthMm, lh = P.layerHeightMm;
    const int kx = std::max(1, int(std::lround(P.cavityCellMm / pw)));
    const int ky = std::max(1, int(std::lround(P.cavityCellMm / pd)));
    const int kz = std::max(1, int(std::lround(P.cavityCellMm / lh)));
    const double cx = kx * pw, cy = ky * pd, cz = kz * lh;
    const int px0 = minX - kx, py0 = minY - ky; // one empty margin cell around the model
    const int gx = (maxX - minX + 1 + kx - 1) / kx + 2;
    const int gy = (maxY - minY + 1 + ky - 1) / ky + 2;
    const int gz = (hi - lo + 1 + kz - 1) / kz;
    const std::size_t cells = std::size_t(gx) * std::size_t(gy);
    const int rx0 = minX, ry0 = minY, rw = maxX - minX + 1, rh = maxY - minY + 1; // decoded region
    const double thr = P.wallMm + (cx + cy + cz) / 6.0; // outside cell centers are about half a cell out
    const double thr2 = thr * thr;
    const double cap = thr + std::max({cx, cy, cz});
    const double unit = cap * cap / 65535.0;
    const int W = int(std::ceil(cap / cz)) + 1; // z window radius in cells
    const std::size_t bytesPerZ = cells * 3;    // uint16 distance + inside byte
    // Window of z cells (distance + inside) plus one cavity byte per cell of the chunk.
    const long long budgetCells = (long long)(P.memoryBudget / std::max<std::size_t>(1, cells));
    const int chunk = std::clamp(int((budgetCells - 3LL * 2 * W) / 4), 8, std::max(8, gz));
    // Cell of each region column / row.
    std::vector<int> xcell(static_cast<std::size_t>(rw) + 1), ycell(static_cast<std::size_t>(rh));
    for (int x = 0; x < rw; ++x) {
        xcell[std::size_t(x)] = (x + rx0 - px0) / kx;
    }
    for (int y = 0; y < rh; ++y) {
        ycell[std::size_t(y)] = (y + ry0 - py0) / ky;
    }

    // World coordinates of a cell center / pixel center.
    auto cellX = [&](int ix) { return (px0 + (ix + 0.5) * kx) * pw - P.originX; };
    auto cellY = [&](int iy) { return (py0 + (iy + 0.5) * ky) * pd - P.originY; };
    auto cellZ = [&](int iz) {
        const int l0 = lo + iz * kz, l1 = std::min(hi, l0 + kz - 1);
        return ((l0 + l1) * 0.5 + 0.5) * lh;
    };

    struct ZCell
    {
        std::vector<std::uint16_t> dist; // squared distance to the outside in `unit`s (capped)
        std::vector<std::uint8_t> inside;
    };
    std::deque<ZCell> window; // z cells [winBase, winBase + window.size())
    int winBase = 0;

    struct Scratch
    {
        std::vector<std::uint8_t> region;
        std::vector<std::uint16_t> counts;
        std::vector<float> grid, f, d, block;
        std::vector<int> v;
        std::vector<float> z;
        std::vector<std::uint8_t> row;
        std::vector<std::uint8_t> lattice; // lattice pixels of one region row
    };
    std::vector<Scratch> scratch(static_cast<std::size_t>(threads));
    const int lineMax = std::max({gx, gy, chunk + 2 * W + 2});
    auto prepare = [&](Scratch& s) {
        if (s.f.empty()) {
            s.f.resize(std::size_t(lineMax));
            s.d.resize(std::size_t(lineMax));
            s.v.resize(std::size_t(lineMax));
            s.z.resize(std::size_t(lineMax) + 1);
        }
    };

    auto computeZ = [&](int k, ZCell& out, Scratch& s) {
        prepare(s);
        s.region.resize(std::size_t(rw) * std::size_t(rh));
        s.counts.assign(cells, 0);
        const int l0 = lo + k * kz, l1 = std::min(hi, l0 + kz - 1);
        // Count pixels lit at least half per cell, straight from the runs.
        for (int l = l0; l <= l1; ++l) {
            const LayerImage& img = layers[std::size_t(l)];
            const std::uint64_t width = std::uint64_t(img.width());
            std::uint64_t pos = 0;
            for (const LayerRun& r : img.runs()) {
                const std::uint64_t end = pos + r.length;
                for (std::uint64_t p = pos; r.value >= 128 && p < end;) {
                    const int y = int(p / width);
                    const std::uint64_t rowEnd = std::min<std::uint64_t>(end, (std::uint64_t(y) + 1) * width);
                    const int xa = int(p % width) - rx0, xb = int(rowEnd - std::uint64_t(y) * width) - rx0;
                    p = rowEnd;
                    if (y < ry0 || y >= ry0 + rh || xb <= 0 || xa >= rw) {
                        continue;
                    }
                    const std::size_t base = std::size_t(ycell[std::size_t(y - ry0)]) * std::size_t(gx);
                    const int ca = xcell[std::size_t(std::max(xa, 0))],
                              cb = xcell[std::size_t(std::min(xb, rw) - 1)];
                    for (int c = ca; c <= cb; ++c) {
                        const int c0 = std::max(xa + rx0, px0 + c * kx),
                                  c1 = std::min(xb + rx0, px0 + (c + 1) * kx);
                        s.counts[base + std::size_t(c)] += std::uint16_t(c1 - c0);
                    }
                }
                pos = end;
            }
        }
        const int need = (kx * ky * (l1 - l0 + 1) + 1) / 2;
        out.inside.assign(cells, 0);
        out.dist.assign(cells, 0);
        // Bounding box of the inside cells; outside it every cell is outside (distance 0).
        int bx0 = gx, by0 = gy, bx1 = -1, by1 = -1;
        for (int y = 0; y < gy; ++y) {
            for (int x = 0; x < gx; ++x) {
                const std::size_t i = std::size_t(y) * std::size_t(gx) + std::size_t(x);
                if (s.counts[i] >= need) {
                    out.inside[i] = 1;
                    bx0 = std::min(bx0, x);
                    bx1 = std::max(bx1, x);
                    by0 = std::min(by0, y);
                    by1 = std::max(by1, y);
                }
            }
        }
        if (bx1 < 0) {
            return;
        }
        // The margin cells around the box are sources; the transform runs inside [b - 1, b + 1].
        bx0 = std::max(0, bx0 - 1);
        by0 = std::max(0, by0 - 1);
        bx1 = std::min(gx - 1, bx1 + 1);
        by1 = std::min(gy - 1, by1 + 1);
        const int bw = bx1 - bx0 + 1, bh = by1 - by0 + 1;
        // Row pass writes transposed (grid[x][y]) so the column pass reads contiguous lines; the column pass
        // writes back row-major into a second buffer.
        s.grid.resize(std::size_t(bw) * std::size_t(bh) * 2);
        float* tr = s.grid.data();
        float* back = tr + std::size_t(bw) * std::size_t(bh);
        // Row pass on a binary row: distance to the nearest outside cell in two sweeps (no envelope needed).
        const float fcx = float(cx);
        for (int y = 0; y < bh; ++y) {
            const std::uint8_t* in =
                out.inside.data() + std::size_t(y + by0) * std::size_t(gx) + std::size_t(bx0);
            int last = -(1 << 29);
            for (int x = 0; x < bw; ++x) {
                if (!in[x]) {
                    last = x;
                }
                s.d[std::size_t(x)] = float(x - last);
            }
            last = 1 << 29;
            for (int x = bw - 1; x >= 0; --x) {
                if (!in[x]) {
                    last = x;
                }
                const float cells1 = std::min(s.d[std::size_t(x)], float(last - x));
                const float dmm = cells1 * fcx;
                tr[std::size_t(x) * std::size_t(bh) + std::size_t(y)] = cells1 > 1e8f ? kInf : dmm * dmm;
            }
        }
        for (int x = 0; x < bw; ++x) {
            edt1d(tr + std::size_t(x) * std::size_t(bh), bh, float(cy), s.d.data(), s.v.data(), s.z.data());
            for (int y = 0; y < bh; ++y) {
                back[std::size_t(y) * std::size_t(bw) + std::size_t(x)] = s.d[std::size_t(y)];
            }
        }
        const float invUnit = float(1.0 / unit);
        for (int y = 0; y < bh; ++y) {
            const float* src = back + std::size_t(y) * std::size_t(bw);
            std::uint16_t* dst = out.dist.data() + std::size_t(y + by0) * std::size_t(gx) + std::size_t(bx0);
            for (int x = 0; x < bw; ++x) {
                dst[x] = std::uint16_t(std::min(65535.0f, std::ceil(src[x] * invUnit)));
            }
        }
    };

    // Lattice (cavity value 2 = kept lattice cell, 3 = candidate while filtering): `below` is the support
    // mask (solid model or kept lattice) of the z cell under the current chunk.
    const std::optional<InfillLattice>& lattice = P.lattice;
    const double latticeExtra = 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz);
    std::vector<std::uint8_t> below(lattice ? cells : 0, 0);
    auto inHole = [&](Vec3d p) {
        return std::any_of(P.holes.begin(), P.holes.end(),
                           [&](const HoleCylinder& c) { return insideCylinder(c, p); });
    };

    UnionFind uf;
    std::vector<std::vector<Run>> prevRuns(static_cast<std::size_t>(gy));
    const double cellVolume = cx * cy * cz;

    for (int k0 = 0; k0 < gz; k0 += chunk) {
        if (stop.stop_requested()) {
            return std::nullopt;
        }
        const int k1 = std::min(gz, k0 + chunk);
        const int w0 = std::max(0, k0 - W), w1 = std::min(gz, k1 + W);
        while (!window.empty() && winBase < w0) {
            window.pop_front();
            ++winBase;
        }
        if (window.empty()) {
            winBase = w0;
        }
        const int have = winBase + int(window.size());
        const int add = w1 - have;
        if (add > 0) {
            const std::size_t first = window.size();
            window.resize(window.size() + std::size_t(add));
            parallelFor(add, threads, [&](int i, int t) {
                computeZ(have + i, window[first + std::size_t(i)], scratch[std::size_t(t)]);
            });
        }
        if (stop.stop_requested()) {
            return std::nullopt;
        }
        result.peakBufferBytes =
            std::max(result.peakBufferBytes, window.size() * bytesPerZ + std::size_t(k1 - k0) * cells);

        // Z pass: exact 3D distances for [k0, k1); the out-of-range neighbours (-1 and gz) are outside.
        const int j0 = std::max(-1, k0 - W), j1 = std::min(gz, k1 - 1 + W); // inclusive
        const int n = j1 - j0 + 1;
        std::vector<std::vector<std::uint8_t>> cavity(std::size_t(k1 - k0), std::vector<std::uint8_t>(cells));
        // Blocks of contiguous columns so each z cell's buffer is read sequentially.
        constexpr int kBlock = 64;
        const int columnBlocks = int((cells + kBlock - 1) / kBlock);
        const auto thrUnits = std::uint16_t(std::min(65535.0, std::floor(thr2 / unit)));
        parallelFor(columnBlocks, threads, [&](int blk, int t) {
            Scratch& s = scratch[std::size_t(t)];
            prepare(s);
            const std::size_t c0 = std::size_t(blk) * kBlock;
            const int nb = int(std::min<std::size_t>(kBlock, cells - c0));
            // The 3D distance is at most the in-layer one: only cells farther than the wall within their
            // layer can become cavity.
            bool needAny = false;
            std::uint8_t need[kBlock] = {};
            for (int k = k0; k < k1; ++k) {
                const std::uint16_t* dk = window[std::size_t(k - winBase)].dist.data() + c0;
                for (int b = 0; b < nb; ++b) {
                    if (dk[b] > thrUnits) {
                        need[b] = 1;
                        needAny = true;
                    }
                }
            }
            if (!needAny) {
                return;
            }
            s.block.resize(std::size_t(kBlock) * std::size_t(n));
            for (int j = j0; j <= j1; ++j) {
                float* col = s.block.data() + std::size_t(j - j0);
                if (j < 0 || j >= gz) {
                    for (int b = 0; b < nb; ++b) {
                        col[std::size_t(b) * std::size_t(n)] = 0.0f;
                    }
                    continue;
                }
                const std::uint16_t* dj = window[std::size_t(j - winBase)].dist.data() + c0;
                for (int b = 0; b < nb; ++b) {
                    col[std::size_t(b) * std::size_t(n)] = float(dj[b]) * float(unit);
                }
            }
            for (int b = 0; b < nb; ++b) {
                if (!need[b]) {
                    continue;
                }
                edt1d(s.block.data() + std::size_t(b) * std::size_t(n), n, float(cz), s.d.data(), s.v.data(),
                      s.z.data());
                for (int k = k0; k < k1; ++k) {
                    if (window[std::size_t(k - winBase)].dist[c0 + std::size_t(b)] > thrUnits &&
                        double(s.d[std::size_t(k - j0)]) > thr2) {
                        cavity[std::size_t(k - k0)][c0 + std::size_t(b)] = 1;
                    }
                }
            }
        });
        if (stop.stop_requested()) {
            return std::nullopt;
        }

        if (lattice) {
            // Candidates: cavity cells near the lattice (radius enlarged by half a cell diagonal) outside
            // holes.
            parallelFor(k1 - k0, threads, [&](int i, int) {
                auto& cav = cavity[std::size_t(i)];
                const double z = cellZ(k0 + i);
                std::vector<std::uint8_t> mask(static_cast<std::size_t>(gx));
                for (int iy = 0; iy < gy; ++iy) {
                    const double y = cellY(iy);
                    std::fill(mask.begin(), mask.end(), std::uint8_t(0));
                    latticeRow(*lattice, y, z, cellX(0) - 0.5 * cx, cx, gx, mask.data(), latticeExtra);
                    for (int ix = 0; ix < gx; ++ix) {
                        std::uint8_t& v = cav[std::size_t(iy) * std::size_t(gx) + std::size_t(ix)];
                        if (v == 1 && mask[std::size_t(ix)] && !inHole({cellX(ix), y, z})) {
                            v = 3;
                        }
                    }
                }
            });
            // Support filter, bottom to top: a candidate stays when a 3×3 neighbourhood below is solid. Each
            // thread owns a strip of rows; a barrier per z cell makes the row below complete before the next
            // z cell.
            const int strips = std::clamp(threads, 1, gy);
            std::barrier sync(strips);
            auto filter = [&](int strip) {
                const int ya = int((long long)gy * strip / strips),
                          yb = int((long long)gy * (strip + 1) / strips);
                for (int k = k0; k < k1; ++k) {
                    auto& cav = cavity[std::size_t(k - k0)];
                    for (int iy = ya; iy < yb; ++iy) {
                        for (int ix = 0; ix < gx; ++ix) {
                            std::uint8_t& v = cav[std::size_t(iy) * std::size_t(gx) + std::size_t(ix)];
                            if (v != 3) {
                                continue;
                            }
                            bool supported = false;
                            for (int dy = -1; dy <= 1 && !supported; ++dy) {
                                const int y = iy + dy;
                                if (y < 0 || y >= gy) {
                                    continue;
                                }
                                const std::uint8_t* b = below.data() + std::size_t(y) * std::size_t(gx);
                                supported = b[ix] || (ix > 0 && b[ix - 1]) || (ix + 1 < gx && b[ix + 1]);
                            }
                            v = supported ? 2 : 1;
                        }
                    }
                    sync.arrive_and_wait(); // every strip has read `below` for this z cell
                    const auto& inside = window[std::size_t(k - winBase)].inside;
                    const double z = cellZ(k);
                    for (int iy = ya; iy < yb; ++iy) {
                        const std::size_t r0 = std::size_t(iy) * std::size_t(gx);
                        for (std::size_t c = r0; c < r0 + std::size_t(gx); ++c) {
                            below[c] = (inside[c] && cav[c] != 1) ? 1 : 0;
                        }
                        // Solid cells cut by a hole or channel support nothing.
                        const double y = cellY(iy);
                        for (const HoleCylinder& h : P.holes) {
                            const double r = h.radius;
                            if (z < std::min(h.a.z, h.b.z) - r || z > std::max(h.a.z, h.b.z) + r ||
                                y < std::min(h.a.y, h.b.y) - r || y > std::max(h.a.y, h.b.y) + r) {
                                continue;
                            }
                            for (int ix = 0; ix < gx; ++ix) {
                                const std::size_t c = r0 + std::size_t(ix);
                                if (below[c] && insideCylinder(h, {cellX(ix), y, z})) {
                                    below[c] = 0;
                                }
                            }
                        }
                    }
                    sync.arrive_and_wait(); // `below` is complete for the next z cell
                }
            };
            {
                std::vector<std::jthread> pool;
                for (int t = 1; t < strips; ++t) {
                    pool.emplace_back(filter, t);
                }
                filter(0);
            }
            if (stop.stop_requested()) {
                return std::nullopt;
            }
        }

        // Clear cavity cells and hole pixels in the model's layers.
        const int l0 = lo + k0 * kz, l1 = std::min(hi, lo + k1 * kz - 1);
        std::vector<std::uint8_t> anyCavity(std::size_t(k1 - k0), 0);
        for (int k = k0; k < k1; ++k) {
            const auto& cav = cavity[std::size_t(k - k0)];
            anyCavity[std::size_t(k - k0)] =
                std::any_of(cav.begin(), cav.end(), [](std::uint8_t v) { return v != 0; }) ? 1 : 0;
        }
        parallelFor(l1 - l0 + 1, threads, [&](int i, int t) {
            const int l = l0 + i;
            Scratch& s = scratch[std::size_t(t)];
            const LayerImage& src = layers[std::size_t(l)];
            if (src.empty()) {
                return;
            }
            const double zMm = (l + 0.5) * lh;
            const bool cut = anyCavity[std::size_t((l - lo) / kz - k0)] != 0;
            const bool holed = std::any_of(P.holes.begin(), P.holes.end(), [&](const HoleCylinder& c) {
                return zMm >= std::min(c.a.z, c.b.z) - c.radius && zMm <= std::max(c.a.z, c.b.z) + c.radius;
            });
            if (!cut && !holed) {
                return;
            }
            // Only the rows of this layer's lit pixels (region columns, rows [sy0, sy0 + sh)).
            const int sy0 = src.minY(), sh = src.maxY() - sy0 + 1;
            s.region.resize(std::size_t(rw) * std::size_t(sh));
            decodeRegion(src, rx0, sy0, rw, sh, s.region.data());
            const std::vector<std::uint8_t>& cav = cavity[std::size_t((l - lo) / kz - k0)];
            if (lattice) {
                s.lattice.resize(std::size_t(rw));
            }
            for (int y = 0; cut && y < sh; ++y) {
                std::uint8_t* row = s.region.data() + std::size_t(y) * std::size_t(rw);
                bool latticeReady = false;
                const std::uint8_t* crow =
                    cav.data() + std::size_t(ycell[std::size_t(y + sy0 - ry0)]) * std::size_t(gx);
                const int ce = xcell[std::size_t(rw - 1)];
                for (int c = xcell[0]; c <= ce; ++c) {
                    if (!crow[c]) {
                        continue;
                    }
                    int e = c + 1;
                    while (e <= ce && crow[e]) {
                        ++e;
                    }
                    const int xa = std::max(0, px0 + c * kx - rx0), xb = std::min(rw, px0 + e * kx - rx0);
                    if (xb > xa) {
                        std::memset(row + xa, 0, std::size_t(xb - xa));
                    }
                    if (lattice) {
                        for (int q = c; q < e; ++q) {
                            if (crow[q] != 2) {
                                continue;
                            }
                            if (!latticeReady) { // lattice pixels of this row, computed once
                                std::fill(s.lattice.begin(), s.lattice.end(), std::uint8_t(0));
                                latticeRow(*lattice, (y + sy0 + 0.5) * pd - P.originY, zMm,
                                           rx0 * pw - P.originX, pw, rw, s.lattice.data());
                                latticeReady = true;
                            }
                            const int qa = std::max(0, px0 + q * kx - rx0),
                                      qb = std::min(rw, px0 + (q + 1) * kx - rx0);
                            for (int x = qa; x < qb; ++x) {
                                if (s.lattice[std::size_t(x)]) {
                                    row[x] = 255;
                                }
                            }
                        }
                    }
                    c = e;
                }
            }
            for (const HoleCylinder& c : P.holes) {
                const double r = c.radius;
                if (zMm < std::min(c.a.z, c.b.z) - r || zMm > std::max(c.a.z, c.b.z) + r) {
                    continue;
                }
                const int xa = std::max(rx0, int(std::floor((std::min(c.a.x, c.b.x) - r + P.originX) / pw)));
                const int xb =
                    std::min(rx0 + rw - 1, int(std::ceil((std::max(c.a.x, c.b.x) + r + P.originX) / pw)));
                const int ya = std::max(sy0, int(std::floor((std::min(c.a.y, c.b.y) - r + P.originY) / pd)));
                const int yb =
                    std::min(sy0 + sh - 1, int(std::ceil((std::max(c.a.y, c.b.y) + r + P.originY) / pd)));
                for (int y = ya; y <= yb; ++y) {
                    std::uint8_t* row = s.region.data() + std::size_t(y - sy0) * std::size_t(rw);
                    const double wy = (y + 0.5) * pd - P.originY;
                    for (int x = xa; x <= xb; ++x) {
                        if (row[x - rx0] != 0 && insideCylinder(c, {(x + 0.5) * pw - P.originX, wy, zMm})) {
                            row[x - rx0] = 0;
                        }
                    }
                }
            }
            LayerImage out(src.width(), src.height());
            s.row.resize(std::size_t(src.width()));
            const int sx0 = src.minX(), sx1 = src.maxX() + 1;
            out.appendDarkRows(sy0);
            for (int y = 0; y < sh; ++y) {
                std::memcpy(s.row.data() + sx0,
                            s.region.data() + std::size_t(y) * std::size_t(rw) + std::size_t(sx0 - rx0),
                            std::size_t(sx1 - sx0));
                out.appendRow(s.row, sx0, sx1);
            }
            out.appendDarkRows(src.height() - sy0 - sh);
            out.shrink();
            layers[std::size_t(l)] = std::move(out);
        });

        // Closed cavities: empty cells (outside, cavity or hole) linked across rows and z cells. Runs of
        // empty cells are found in parallel, then labelled and linked in order.
        std::vector<std::vector<std::vector<Run>>> zruns(std::size_t(k1 - k0));
        parallelFor(k1 - k0, threads, [&](int i, int t) {
            const int k = k0 + i;
            const ZCell& zc = window[std::size_t(k - winBase)];
            const std::vector<std::uint8_t>& cav = cavity[std::size_t(i)];
            Scratch& s = scratch[std::size_t(t)];
            s.row.assign(cells, 0); // empty mask
            for (std::size_t c = 0; c < cells; ++c) {
                s.row[c] = (!zc.inside[c] || cav[c] == 1) ? 1 : 0;
            }
            const double zMm = cellZ(k);
            for (const HoleCylinder& c : P.holes) {
                const double r = c.radius;
                if (zMm < std::min(c.a.z, c.b.z) - r - cz || zMm > std::max(c.a.z, c.b.z) + r + cz) {
                    continue;
                }
                for (int iy = 0; iy < gy; ++iy) {
                    const double wy = cellY(iy);
                    if (wy < std::min(c.a.y, c.b.y) - r - cy || wy > std::max(c.a.y, c.b.y) + r + cy) {
                        continue;
                    }
                    for (int ix = 0; ix < gx; ++ix) {
                        const double wx = cellX(ix);
                        if (wx < std::min(c.a.x, c.b.x) - r - cx || wx > std::max(c.a.x, c.b.x) + r + cx) {
                            continue;
                        }
                        if (insideCylinder(c, {wx, wy, zMm})) {
                            s.row[std::size_t(iy) * std::size_t(gx) + std::size_t(ix)] = 1;
                        }
                    }
                }
            }
            auto& rows = zruns[std::size_t(i)];
            rows.assign(std::size_t(gy), {});
            for (int iy = 0; iy < gy; ++iy) {
                const std::uint8_t* e = s.row.data() + std::size_t(iy) * std::size_t(gx);
                int ix = 0;
                while (ix < gx) {
                    if (!e[ix]) {
                        ++ix;
                        continue;
                    }
                    int end = ix + 1;
                    while (end < gx && e[end]) {
                        ++end;
                    }
                    rows[std::size_t(iy)].push_back({ix, end, 0});
                    ix = end;
                }
            }
        });
        for (int k = k0; k < k1; ++k) {
            auto& rows = zruns[std::size_t(k - k0)];
            for (int iy = 0; iy < gy; ++iy) {
                auto& runs = rows[std::size_t(iy)];
                for (Run& r : runs) {
                    const std::uint32_t label = uf.make();
                    const double len = r.b - r.a;
                    uf.count[label] = len;
                    uf.sx[label] = len * (r.a + r.b - 1) * 0.5;
                    uf.sy[label] = len * iy;
                    uf.sz[label] = len * k;
                    const bool border = r.a == 0 || r.b == gx || iy == 0 || iy == gy - 1;
                    const bool top = k == gz - 1;
                    const bool bottom = k == 0 && !onPlate;
                    uf.outside[label] = (border || top || bottom) ? 1 : 0;
                    r.label = label;
                }
                // Previous row of this z cell, and the same row of the previous z cell (both sorted by a).
                auto link = [&](const std::vector<Run>& other) {
                    std::size_t j = 0;
                    for (const Run& r : runs) {
                        while (j < other.size() && other[j].b <= r.a) {
                            ++j;
                        }
                        for (std::size_t q = j; q < other.size() && other[q].a < r.b; ++q) {
                            uf.unite(r.label, other[q].label);
                        }
                    }
                };
                if (iy > 0) {
                    link(rows[std::size_t(iy) - 1]);
                }
                if (k > 0) {
                    link(prevRuns[std::size_t(iy)]);
                }
            }
            prevRuns = std::move(rows);
        }
    }

    // Report closed components.
    for (std::uint32_t i = 0; i < uf.parent.size(); ++i) {
        if (uf.find(i) != i || uf.outside[i]) {
            continue;
        }
        const double volume = uf.count[i] * cellVolume;
        if (volume < P.minTrappedMm3) {
            continue;
        }
        const double n = uf.count[i];
        const double mx = uf.sx[i] / n, my = uf.sy[i] / n, mz = uf.sz[i] / n;
        TrappedCavity t;
        t.object = P.tag;
        t.volumeMm3 = volume;
        t.center = {(px0 + (mx + 0.5) * kx) * pw - P.originX, (py0 + (my + 0.5) * ky) * pd - P.originY,
                    (lo + (mz + 0.5) * kz) * lh};
        result.trapped.push_back(t);
    }
    std::sort(result.trapped.begin(), result.trapped.end(),
              [](const TrappedCavity& a, const TrappedCavity& b) { return a.volumeMm3 > b.volumeMm3; });
    return result;
}

} // namespace resintinker::core
