#include "resintinker/core/slicer.hpp"

#include "resintinker/core/hollow.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <thread>

namespace resintinker::core {
namespace {

// Oriented segment of a layer's cross-section in pixel space, y0 < y1; dir = winding contribution.
struct Edge
{
    float x0, y0, x1, y1;
    int dir;
};

// Edge prepared for the sub-row sweep: sub-rows [kStart, kEnd), x at kStart, dx per sub-row.
struct PendingEdge
{
    int kStart, kEnd;
    float x, dx;
    int dir;
};

struct ActiveEdge
{
    int kEnd;
    float x, dx;
    int dir;
};

struct Crossing
{
    float x;
    int dir;
};

// Scanline rasterizer for one layer: nonzero winding, S sub-rows per pixel row, exact horizontal coverage.
class LayerRasterizer
{
public:
    LayerRasterizer(int width, int height, int subRows) : m_w(width), m_h(height), m_s(subRows)
    {
        m_cov.assign(std::size_t(width), 0.0f);
        m_row.assign(std::size_t(width), 0);
    }

    LayerImage rasterize(const std::vector<Edge>& edges)
    {
        LayerImage img(m_w, m_h);
        const float s = float(m_s);
        m_pending.clear();
        for (const Edge& e : edges) {
            const int kStart = std::max(0, int(std::ceil(e.y0 * s - 0.5f)));
            const int kEnd = std::min(m_h * m_s, int(std::ceil(e.y1 * s - 0.5f)));
            if (kStart >= kEnd) {
                continue;
            }
            const float slope = (e.x1 - e.x0) / (e.y1 - e.y0); // dx per pixel of y
            const float yStart = (float(kStart) + 0.5f) / s;
            m_pending.push_back({kStart, kEnd, e.x0 + (yStart - e.y0) * slope, slope / s, e.dir});
        }
        if (m_pending.empty()) {
            img.appendDarkRows(m_h);
            return img;
        }
        std::sort(m_pending.begin(), m_pending.end(),
                  [](const PendingEdge& a, const PendingEdge& b) { return a.kStart < b.kStart; });
        const int rowFirst = m_pending.front().kStart / m_s;
        int rowLast = 0;
        for (const PendingEdge& p : m_pending) {
            rowLast = std::max(rowLast, (p.kEnd - 1) / m_s);
        }
        img.appendDarkRows(rowFirst);
        m_active.clear();
        std::size_t next = 0;
        const float weight = 1.0f / s;
        for (int row = rowFirst; row <= rowLast; ++row) {
            int xMin = m_w, xMax = 0;
            for (int sub = 0; sub < m_s; ++sub) {
                const int k = row * m_s + sub;
                m_active.erase(std::remove_if(m_active.begin(), m_active.end(),
                                              [k](const ActiveEdge& a) { return a.kEnd <= k; }),
                               m_active.end());
                while (next < m_pending.size() && m_pending[next].kStart <= k) {
                    const PendingEdge& p = m_pending[next++];
                    m_active.push_back({p.kEnd, p.x + p.dx * float(k - p.kStart), p.dx, p.dir});
                }
                if (m_active.size() < 2) {
                    for (ActiveEdge& a : m_active) {
                        a.x += a.dx;
                    }
                    continue;
                }
                m_cross.clear();
                for (ActiveEdge& a : m_active) {
                    m_cross.push_back({a.x, a.dir});
                    a.x += a.dx;
                }
                std::sort(m_cross.begin(), m_cross.end(),
                          [](const Crossing& a, const Crossing& b) { return a.x < b.x; });
                int winding = 0;
                for (std::size_t i = 0; i + 1 < m_cross.size(); ++i) {
                    winding += m_cross[i].dir;
                    if (winding != 0) {
                        addSpan(m_cross[i].x, m_cross[i + 1].x, weight, xMin, xMax);
                    }
                }
            }
            if (xMin >= xMax) {
                img.appendDarkRows(1);
                continue;
            }
            for (int x = xMin; x < xMax; ++x) {
                const float c = m_cov[std::size_t(x)];
                m_cov[std::size_t(x)] = 0.0f;
                m_row[std::size_t(x)] = m_s == 1
                                            ? (c >= 0.5f ? 255 : 0)
                                            : std::uint8_t(std::clamp(std::lround(c * 255.0f), 0L, 255L));
            }
            img.appendRow(m_row, xMin, xMax);
        }
        img.appendDarkRows(m_h - rowLast - 1);
        img.shrink();
        return img;
    }

private:
    void addSpan(float xa, float xb, float w, int& xMin, int& xMax)
    {
        xa = std::max(xa, 0.0f);
        xb = std::min(xb, float(m_w));
        if (xb <= xa) {
            return;
        }
        const int ia = int(xa);
        const int ib = std::min(int(xb), m_w - 1);
        xMin = std::min(xMin, ia);
        xMax = std::max(xMax, ib + 1);
        if (ia == ib) {
            m_cov[std::size_t(ia)] += (xb - xa) * w;
            return;
        }
        m_cov[std::size_t(ia)] += (float(ia + 1) - xa) * w;
        for (int x = ia + 1; x < ib; ++x) {
            m_cov[std::size_t(x)] += w;
        }
        m_cov[std::size_t(ib)] += (xb - float(ib)) * w;
    }

    int m_w, m_h, m_s;
    std::vector<float> m_cov;
    std::vector<std::uint8_t> m_row;
    std::vector<PendingEdge> m_pending;
    std::vector<ActiveEdge> m_active;
    std::vector<Crossing> m_cross;
};

// Capsules around oriented outline segments (pixel space): the band ∂F ⊕ disc(r) as counter-clockwise polygons, r in
// mm converted per axis. Appended to `edges` with the same winding convention as the fill (nonzero union). The arcs
// use as few vertices as keep the chord error under half a pixel.
void appendCapsules(const std::vector<std::array<float, 4>>& segments, double r, double sx, double sy,
                    std::vector<Edge>& edges)
{
    const double rpx = r * std::max(sx, sy);
    const double maxStep = rpx > 0.5 ? 2.0 * std::acos(1.0 - 0.5 / rpx) : std::numbers::pi;
    const int arc = std::clamp(int(std::ceil(std::numbers::pi / maxStep)), 1, 16); // segments per half-circle
    // Unit offsets of the arc vertices around b in the segment frame (u along, n to the left): angle −90°…+90°.
    std::array<std::array<double, 2>, 17> table{};
    for (int i = 0; i <= arc; ++i) {
        const double a = -std::numbers::pi / 2 + std::numbers::pi * i / arc;
        table[std::size_t(i)] = {std::cos(a), std::sin(a)};
    }
    auto push = [&](float ax, float ay, float bx, float by) {
        if (ay < by) {
            edges.push_back({ax, ay, bx, by, +1});
        } else if (ay > by) {
            edges.push_back({bx, by, ax, ay, -1});
        }
    };
    for (const auto& s : segments) {
        const double ax = s[0] / sx, ay = s[1] / sy, bx = s[2] / sx, by = s[3] / sy; // mm
        double ux = bx - ax, uy = by - ay;
        const double len = std::hypot(ux, uy);
        if (len > 1e-12) {
            ux /= len;
            uy /= len;
        } else {
            ux = 1;
            uy = 0;
        }
        const double nx = -uy, ny = ux;
        // Right side a→b, arc around b, left side b→a, arc around a (counter-clockwise).
        float fx = 0, fy = 0, px = 0, py = 0;
        bool first = true;
        auto vertex = [&](double x, double y) {
            const float vx = float(x * sx), vy = float(y * sy);
            if (first) {
                fx = vx;
                fy = vy;
                first = false;
            } else {
                push(px, py, vx, vy);
            }
            px = vx;
            py = vy;
        };
        for (int i = 0; i <= arc; ++i) {
            const auto& t = table[std::size_t(i)];
            vertex(bx + r * (t[0] * ux + t[1] * nx), by + r * (t[0] * uy + t[1] * ny));
        }
        for (int i = 0; i <= arc; ++i) { // around a, rotated by 180°
            const auto& t = table[std::size_t(i)];
            vertex(ax - r * (t[0] * ux + t[1] * nx), ay - r * (t[0] * uy + t[1] * ny));
        }
        push(px, py, fx, fy);
    }
}

// Intersection of the triangle with the plane z = zp. Vertices with z >= zp count as above, so edges shared
// by neighbouring triangles always agree and the cross-section is watertight.
bool cutTriangle(const float* v, float zp, float& ax, float& ay, float& bx, float& by)
{
    const bool up[3] = {v[2] >= zp, v[5] >= zp, v[8] >= zp};
    if (up[0] == up[1] && up[1] == up[2]) {
        return false;
    }
    float pts[4];
    int n = 0;
    for (int i = 0; i < 3; ++i) {
        const int j = (i + 1) % 3;
        if (up[i] != up[j]) {
            const float* p = v + 3 * i;
            const float* q = v + 3 * j;
            const float t = (zp - p[2]) / (q[2] - p[2]);
            pts[n++] = p[0] + (q[0] - p[0]) * t;
            pts[n++] = p[1] + (q[1] - p[1]) * t;
        }
    }
    ax = pts[0];
    ay = pts[1];
    bx = pts[2];
    by = pts[3];
    return true;
}

} // namespace

std::shared_ptr<const SliceHollow> makeSliceHollow(const HollowState* state, const Mat3d& linear,
                                                   const Vec3d& translation)
{
    if (!state || (!state->enabled && state->holes.empty())) {
        return nullptr;
    }
    auto h = std::make_shared<SliceHollow>();
    h->cavity = state->enabled;
    h->wallMm = state->wall;
    h->linear = linear;
    h->translation = translation;
    for (const DrainHole& hole : state->holes) {
        if (hole.through) {
            h->through.push_back(hole);
        } else {
            const auto c = holeCylinders(hole, linear, translation);
            h->holes.insert(h->holes.end(), c.begin(), c.end());
        }
    }
    if (state->enabled && state->infill.enabled) {
        h->infill = state->infill;
    }
    return h;
}

SliceInput SliceInput::forPrinter(const PrinterProfile& printer, double layerHeightMm, int antiAliasing)
{
    SliceInput in;
    in.resolutionX = printer.resolutionX;
    in.resolutionY = printer.resolutionY;
    in.screenWidthMm = printer.screenWidthMm;
    in.screenDepthMm = printer.screenDepthMm;
    in.layerHeightMm = layerHeightMm;
    in.antiAliasing = antiAliasing;
    return in;
}

std::size_t SliceResult::memoryBytes() const
{
    std::size_t total = layers.capacity() * sizeof(LayerImage);
    for (const LayerImage& l : layers) {
        total += l.runs().capacity() * sizeof(LayerRun);
    }
    return total;
}

namespace {

// Rasterizes `objects` into `out` (layerCount layers, already sized). Returns false when stopped.
bool rasterizeObjects(const SliceInput& in, const std::vector<const SliceObject*>& objects, int layerCount,
                      std::vector<LayerImage>& out, SliceProgress* progress, std::stop_token stop,
                      int threads)
{
    const int subRows = std::clamp(in.antiAliasing, 1, 16);
    std::size_t triCount = 0;
    for (const SliceObject* o : objects) {
        triCount += o->mesh ? o->mesh->triangleCount() : 0;
    }
    if (triCount == 0) {
        for (LayerImage& l : out) {
            l = LayerImage(in.resolutionX, in.resolutionY);
            l.appendDarkRows(in.resolutionY);
        }
        return true;
    }
    // 1. World-space triangles (in pixel units for X/Y, mm for Z).
    const double sx = in.resolutionX / in.screenWidthMm, sy = in.resolutionY / in.screenDepthMm;
    const double ox = in.screenWidthMm / 2, oy = in.screenDepthMm / 2;
    std::vector<float> tris(triCount * 9);
    {
        std::size_t base = 0;
        std::vector<std::jthread> pool;
        for (const SliceObject* o : objects) {
            if (!o->mesh) {
                continue;
            }
            const auto& pos = o->mesh->positions();
            const std::size_t n = pos.size() / 3; // vertices
            const std::size_t chunk = std::max<std::size_t>(1, (n + threads - 1) / std::size_t(threads));
            for (std::size_t start = 0; start < n; start += chunk) {
                const std::size_t end = std::min(n, start + chunk);
                pool.emplace_back([&, start, end, base, m = o->linear, t = o->translation] {
                    for (std::size_t i = start; i < end; ++i) {
                        const Vec3d p{pos[3 * i], pos[3 * i + 1], pos[3 * i + 2]};
                        const Vec3d w = m * p + t;
                        float* dst = &tris[base * 3 + 3 * i];
                        dst[0] = float((w.x + ox) * sx);
                        dst[1] = float((w.y + oy) * sy);
                        dst[2] = float(w.z);
                    }
                });
            }
            base += n;
        }
    }
    if (stop.stop_requested()) {
        return false;
    }
    const double lh = in.layerHeightMm;
    // 2. Layers and per-triangle layer ranges (a triangle crosses layer i when zmin < z_i <= zmax).
    std::vector<int> firstLayer(triCount), lastLayer(triCount);
    std::vector<int> bucketStart(std::size_t(layerCount) + 1, 0);
    for (std::size_t t = 0; t < triCount; ++t) {
        const float* v = &tris[9 * t];
        const double lo = std::min({v[2], v[5], v[8]}), hi = std::max({v[2], v[5], v[8]});
        int a = int(std::floor(lo / lh - 0.5)) + 1;
        int b = int(std::floor(hi / lh - 0.5));
        a = std::max(a, 0);
        b = std::min(b, layerCount - 1);
        firstLayer[t] = a;
        lastLayer[t] = b;
        if (a <= b) {
            ++bucketStart[std::size_t(a) + 1];
        }
    }
    for (int i = 0; i < layerCount; ++i) {
        bucketStart[std::size_t(i) + 1] += bucketStart[std::size_t(i)];
    }
    std::vector<std::uint32_t> byFirst(std::size_t(bucketStart.back()));
    {
        std::vector<int> fill(bucketStart.begin(), bucketStart.end() - 1);
        for (std::size_t t = 0; t < triCount; ++t) {
            if (firstLayer[t] <= lastLayer[t]) {
                byFirst[std::size_t(fill[std::size_t(firstLayer[t])]++)] = std::uint32_t(t);
            }
        }
    }

    // 3. Rasterize: contiguous layer chunks handed out dynamically; each worker keeps an incremental active
    //    triangle list within its chunk.
    const int chunkLayers = std::max(1, std::min(64, layerCount / (threads * 4) + 1));
    std::atomic<int> nextChunk{0};
    std::atomic<bool> stopped{false};
    auto worker = [&] {
        LayerRasterizer raster(in.resolutionX, in.resolutionY, subRows);
        std::vector<std::uint32_t> active;
        std::vector<Edge> edges;
        std::vector<Edge> band;
        std::vector<std::array<float, 4>> outline; // oriented segments incl. horizontal ones (for the band)
        for (;;) {
            const int c0 = nextChunk.fetch_add(chunkLayers);
            if (c0 >= layerCount || stopped) {
                return;
            }
            const int c1 = std::min(layerCount, c0 + chunkLayers);
            // Triangles already active at c0: first <= c0 <= last.
            active.clear();
            for (int b = 0; b <= c0; ++b) {
                for (int i = bucketStart[std::size_t(b)]; i < bucketStart[std::size_t(b) + 1]; ++i) {
                    const std::uint32_t t = byFirst[std::size_t(i)];
                    if (lastLayer[t] >= c0 && b < c0) {
                        active.push_back(t);
                    }
                }
            }
            for (int layer = c0; layer < c1; ++layer) {
                if (stop.stop_requested()) {
                    stopped = true;
                    return;
                }
                for (int i = bucketStart[std::size_t(layer)]; i < bucketStart[std::size_t(layer) + 1]; ++i) {
                    active.push_back(byFirst[std::size_t(i)]);
                }
                active.erase(std::remove_if(active.begin(), active.end(),
                                            [&](std::uint32_t t) { return lastLayer[t] < layer; }),
                             active.end());
                const float zp = float((layer + 0.5) * lh);
                const double offset = in.offsetMm(layer);
                edges.clear();
                outline.clear();
                for (const std::uint32_t t : active) {
                    const float* v = &tris[9 * std::size_t(t)];
                    float ax, ay, bx, by;
                    if (!cutTriangle(v, zp, ax, ay, bx, by)) {
                        continue;
                    }
                    // Outward normal's XY decides the direction: contour runs counter-clockwise around solid.
                    const float ux = v[3] - v[0], uy = v[4] - v[1], uz = v[5] - v[2];
                    const float wx = v[6] - v[0], wy = v[7] - v[1], wz = v[8] - v[2];
                    const float nx = uy * wz - uz * wy, ny = uz * wx - ux * wz;
                    // Direction along (-ny, nx); flip the segment if it points the other way.
                    if ((bx - ax) * -ny + (by - ay) * nx < 0) {
                        std::swap(ax, bx);
                        std::swap(ay, by);
                    }
                    if (offset != 0) {
                        outline.push_back({ax, ay, bx, by});
                    }
                    if (ay == by) {
                        continue; // horizontal in pixel space: no sub-row crossing
                    }
                    // Winding: +1 for upward (in y) segments, -1 for downward; store with y0 < y1.
                    if (ay < by) {
                        edges.push_back({ax, ay, bx, by, +1});
                    } else {
                        edges.push_back({bx, by, ax, ay, -1});
                    }
                }
                out[std::size_t(layer)] = raster.rasterize(edges);
                if (offset != 0 && !outline.empty()) {
                    band.clear();
                    appendCapsules(outline, std::abs(offset), sx, sy, band);
                    const LayerImage b = raster.rasterize(band);
                    out[std::size_t(layer)] = offset > 0 ? LayerImage::maxOf(out[std::size_t(layer)], b)
                                                         : LayerImage::minusOf(out[std::size_t(layer)], b);
                }
                if (progress) {
                    progress->layersDone.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }
    };
    {
        std::vector<std::jthread> pool;
        for (int i = 0; i < threads; ++i) {
            pool.emplace_back(worker);
        }
    }
    return !(stopped || stop.stop_requested());
}

} // namespace

std::optional<SliceResult> slice(const SliceInput& in, SliceProgress* progress, std::stop_token stop,
                                 int threads)
{
    const auto t0 = std::chrono::steady_clock::now();
    if (in.resolutionX <= 0 || in.resolutionY <= 0 || in.screenWidthMm <= 0 || in.screenDepthMm <= 0 ||
        in.layerHeightMm <= 0) {
        return std::nullopt;
    }
    if (threads <= 0) {
        threads = int(std::max(1u, std::thread::hardware_concurrency()));
    }
    // Layer count from the highest point of all objects; hollowed objects are rasterized on their own.
    std::vector<const SliceObject*> solid, hollowed;
    double zMax = 0;
    std::size_t triCount = 0;
    for (const SliceObject& o : in.objects) {
        if (!o.mesh || o.mesh->triangleCount() == 0) {
            continue;
        }
        triCount += o.mesh->triangleCount();
        const auto& pos = o.mesh->positions();
        const Vec3d row{o.linear.m[2][0], o.linear.m[2][1], o.linear.m[2][2]};
        for (std::size_t i = 0; i + 2 < pos.size(); i += 3) {
            zMax = std::max(zMax, row.x * pos[i] + row.y * pos[i + 1] + row.z * pos[i + 2] + o.translation.z);
        }
        (o.hollow ? hollowed : solid).push_back(&o);
    }
    if (triCount == 0) {
        return std::nullopt;
    }
    const double lh = in.layerHeightMm;
    const int layerCount = std::max(0, int(std::ceil(float(zMax) / lh - 1e-9)));
    if (layerCount == 0) {
        return std::nullopt;
    }
    SliceResult result;
    result.layers.resize(std::size_t(layerCount));
    result.width = in.resolutionX;
    result.height = in.resolutionY;
    result.layerHeightMm = lh;
    result.pixelWidthMm = in.screenWidthMm / in.resolutionX;
    result.pixelDepthMm = in.screenDepthMm / in.resolutionY;
    if (progress) {
        progress->layersTotal = layerCount * int(1 + 2 * hollowed.size());
        progress->layersDone = 0;
    }
    if (!rasterizeObjects(in, solid, layerCount, result.layers, progress, stop, threads)) {
        return std::nullopt;
    }
    for (const SliceObject* o : hollowed) {
        const auto th = std::chrono::steady_clock::now();
        std::vector<LayerImage> own(static_cast<std::size_t>(layerCount));
        if (!rasterizeObjects(in, {o}, layerCount, own, progress, stop, threads)) {
            return std::nullopt;
        }
        HollowLayerParams hp;
        hp.width = in.resolutionX;
        hp.height = in.resolutionY;
        hp.pixelWidthMm = result.pixelWidthMm;
        hp.pixelDepthMm = result.pixelDepthMm;
        hp.layerHeightMm = lh;
        hp.originX = in.screenWidthMm / 2;
        hp.originY = in.screenDepthMm / 2;
        hp.wallMm = o->hollow->wallMm;
        hp.holes = o->hollow->holes;
        if (!o->hollow->through.empty()) {
            const std::shared_ptr<const Bvh> bvh =
                in.bvhs ? in.bvhs->get(o->mesh) : std::make_shared<const Bvh>(o->mesh);
            const std::optional<double> wall =
                o->hollow->cavity ? std::optional<double>(o->hollow->wallMm) : std::nullopt;
            for (DrainHole hole : o->hollow->through) {
                hole.depth = resolveHoleDepth(hole, *bvh, o->hollow->linear, wall).depth;
                const auto c = holeCylinders(hole, o->hollow->linear, o->hollow->translation);
                hp.holes.insert(hp.holes.end(), c.begin(), c.end());
            }
        }
        hp.cavityCellMm = in.cavityCellMm;
        hp.tag = o->tag;
        hp.threads = threads;
        if (!o->hollow->cavity) {
            if (!cutHoles(own, hp, stop)) {
                return std::nullopt;
            }
            for (int i = 0; i < layerCount; ++i) {
                LayerImage& dst = result.layers[std::size_t(i)];
                LayerImage& src = own[std::size_t(i)];
                if (!src.empty()) {
                    dst = dst.empty() ? std::move(src) : LayerImage::maxOf(dst, src);
                }
            }
            if (progress) {
                progress->layersDone.fetch_add(layerCount, std::memory_order_relaxed);
            }
            result.hollowSeconds +=
                std::chrono::duration<double>(std::chrono::steady_clock::now() - th).count();
            continue;
        }
        if (const auto& infill = o->hollow->infill) {
            const Boundsd b = transformedBounds(o->mesh->positions(), o->linear);
            if (b.valid) {
                const Vec3d c = b.center() + o->translation;
                hp.lattice = InfillLattice{{c.x, c.y, b.min.z + o->translation.z},
                                           infill->cellMm,
                                           infill->strutMm * 0.5,
                                           infill->braces};
            }
        }
        hp.cavityCellMm = in.cavityCellMm;
        hp.tag = o->tag;
        hp.threads = threads;
        auto hr = hollowLayers(own, hp, stop);
        if (!hr) {
            return std::nullopt;
        }
        result.trapped.insert(result.trapped.end(), hr->trapped.begin(), hr->trapped.end());
        result.hollowBufferBytes = std::max(result.hollowBufferBytes, hr->peakBufferBytes);
        for (int i = 0; i < layerCount; ++i) {
            LayerImage& dst = result.layers[std::size_t(i)];
            LayerImage& src = own[std::size_t(i)];
            if (src.empty()) {
                continue;
            }
            dst = dst.empty() ? std::move(src) : LayerImage::maxOf(dst, src);
        }
        if (progress) {
            progress->layersDone.fetch_add(layerCount, std::memory_order_relaxed);
        }
        result.hollowSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - th).count();
    }
    // No layers at the end of the print that come out empty in the file: a drain hole can cut away a model's top,
    // and a pointed top can leave a last layer below 1/16 of a pixel (gone in 16-level formats).
    auto printable = [](const LayerImage& layer) {
        return std::any_of(layer.runs().begin(), layer.runs().end(),
                           [](const LayerRun& r) { return r.value >= kMinPrintableValue; });
    };
    if (std::any_of(result.layers.begin(), result.layers.end(), printable)) {
        while (!printable(result.layers.back())) {
            result.layers.pop_back();
        }
    } else if (!hollowed.empty()) {
        return std::nullopt; // holes cut the whole model away
    }
    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return result;
}

} // namespace resintinker::core
