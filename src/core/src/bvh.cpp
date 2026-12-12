#include "resintinker/core/bvh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace resintinker::core {
namespace {

constexpr int kBins = 16;
constexpr std::uint32_t kLeafSize = 4;

struct Box
{
    Vec3 lo{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
            std::numeric_limits<float>::max()};
    Vec3 hi{-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
            -std::numeric_limits<float>::max()};
    void grow(Vec3 p)
    {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    void grow(const Box& b)
    {
        grow(b.lo);
        grow(b.hi);
    }
    [[nodiscard]] float area() const
    {
        const Vec3 e = hi - lo;
        if (e.x < 0) {
            return 0;
        }
        return 2.0f * (e.x * e.y + e.y * e.z + e.z * e.x);
    }
};

float axisOf(Vec3 v, int a)
{
    return a == 0 ? v.x : (a == 1 ? v.y : v.z);
}

// Ray / box slab test; returns the entry distance or +inf.
float hitBox(Vec3 bmin, Vec3 bmax, Vec3 o, Vec3 inv, float tMin, float tMax)
{
    float t0 = (bmin.x - o.x) * inv.x;
    float t1 = (bmax.x - o.x) * inv.x;
    float lo = std::min(t0, t1);
    float hi = std::max(t0, t1);
    t0 = (bmin.y - o.y) * inv.y;
    t1 = (bmax.y - o.y) * inv.y;
    lo = std::max(lo, std::min(t0, t1));
    hi = std::min(hi, std::max(t0, t1));
    t0 = (bmin.z - o.z) * inv.z;
    t1 = (bmax.z - o.z) * inv.z;
    lo = std::max(lo, std::min(t0, t1));
    hi = std::min(hi, std::max(t0, t1));
    lo = std::max(lo, tMin);
    hi = std::min(hi, tMax);
    return lo <= hi ? lo : std::numeric_limits<float>::infinity();
}

} // namespace

Bvh::Bvh(std::shared_ptr<const Mesh> mesh) : m_mesh(std::move(mesh))
{
    build();
}

void Bvh::build()
{
    const auto& pos = m_mesh->positions();
    const auto n = static_cast<std::uint32_t>(m_mesh->triangleCount());
    m_order.resize(n);
    std::vector<Box> boxes(n);
    std::vector<Vec3> centers(n);
    for (std::uint32_t i = 0; i < n; ++i) {
        m_order[i] = i;
        const float* p = pos.data() + std::size_t{i} * 9;
        Box b;
        b.grow(Vec3{p[0], p[1], p[2]});
        b.grow(Vec3{p[3], p[4], p[5]});
        b.grow(Vec3{p[6], p[7], p[8]});
        boxes[i] = b;
        centers[i] = (b.lo + b.hi) * 0.5f;
    }
    m_nodes.clear();
    m_nodes.reserve(n > 0 ? 2 * n / kLeafSize + 1 : 1);
    m_nodes.push_back({});
    struct Task
    {
        std::uint32_t node, first, count;
    };
    std::vector<Task> stack;
    stack.push_back({0, 0, n});
    while (!stack.empty()) {
        const Task task = stack.back();
        stack.pop_back();
        Box bounds;
        Box cb; // centroid bounds
        for (std::uint32_t i = task.first; i < task.first + task.count; ++i) {
            bounds.grow(boxes[m_order[i]]);
            cb.grow(centers[m_order[i]]);
        }
        Node& node = m_nodes[task.node];
        node.bmin = bounds.lo;
        node.bmax = bounds.hi;
        node.first = task.first;
        node.count = task.count;
        if (task.count <= kLeafSize) {
            continue;
        }
        // Binned SAH over the widest centroid axis.
        const Vec3 ext = cb.hi - cb.lo;
        int axis = 0;
        if (ext.y > ext.x) {
            axis = 1;
        }
        if (ext.z > axisOf(ext, axis)) {
            axis = 2;
        }
        const float lo = axisOf(cb.lo, axis);
        const float width = axisOf(ext, axis);
        if (width <= 0) {
            continue; // all centroids coincide: keep as a leaf
        }
        std::array<Box, kBins> binBox{};
        std::array<std::uint32_t, kBins> binCount{};
        const float scale = static_cast<float>(kBins) / width;
        auto binOf = [&](std::uint32_t tri) {
            return std::min(kBins - 1, static_cast<int>((axisOf(centers[tri], axis) - lo) * scale));
        };
        for (std::uint32_t i = task.first; i < task.first + task.count; ++i) {
            const int b = binOf(m_order[i]);
            binBox[static_cast<std::size_t>(b)].grow(boxes[m_order[i]]);
            ++binCount[static_cast<std::size_t>(b)];
        }
        std::array<float, kBins - 1> leftCost{};
        Box acc;
        std::uint32_t accN = 0;
        for (int i = 0; i < kBins - 1; ++i) {
            acc.grow(binBox[static_cast<std::size_t>(i)]);
            accN += binCount[static_cast<std::size_t>(i)];
            leftCost[static_cast<std::size_t>(i)] = acc.area() * static_cast<float>(accN);
        }
        acc = Box{};
        accN = 0;
        float best = std::numeric_limits<float>::max();
        int split = -1;
        for (int i = kBins - 1; i > 0; --i) {
            acc.grow(binBox[static_cast<std::size_t>(i)]);
            accN += binCount[static_cast<std::size_t>(i)];
            const float cost =
                leftCost[static_cast<std::size_t>(i - 1)] + acc.area() * static_cast<float>(accN);
            if (cost < best) {
                best = cost;
                split = i;
            }
        }
        if (split < 0 || best >= bounds.area() * static_cast<float>(task.count)) {
            if (task.count <= 4 * kLeafSize) {
                continue; // splitting does not pay off
            }
        }
        auto mid = std::partition(m_order.begin() + task.first, m_order.begin() + task.first + task.count,
                                  [&](std::uint32_t tri) { return binOf(tri) < split; });
        auto leftCount = static_cast<std::uint32_t>(mid - (m_order.begin() + task.first));
        if (leftCount == 0 || leftCount == task.count) {
            leftCount = task.count / 2; // degenerate: median split by order
            std::nth_element(m_order.begin() + task.first, m_order.begin() + task.first + leftCount,
                             m_order.begin() + task.first + task.count,
                             [&](std::uint32_t a, std::uint32_t b) {
                                 return axisOf(centers[a], axis) < axisOf(centers[b], axis);
                             });
        }
        const auto left = static_cast<std::uint32_t>(m_nodes.size());
        m_nodes.push_back({});
        m_nodes.push_back({});
        Node& parent = m_nodes[task.node]; // re-fetch: push_back may reallocate
        parent.first = left;
        parent.count = 0;
        stack.push_back({left, task.first, leftCount});
        stack.push_back({left + 1, task.first + leftCount, task.count - leftCount});
    }
}

std::optional<RayHit> Bvh::intersect(Vec3 o, Vec3 d, float tMin, float tMax) const
{
    if (m_order.empty()) {
        return std::nullopt;
    }
    const auto inv = [](float v) { return v != 0.0f ? 1.0f / v : std::copysign(3.0e38f, v); };
    const Vec3 invD{inv(d.x), inv(d.y), inv(d.z)};
    const auto& pos = m_mesh->positions();
    std::optional<RayHit> best;
    float bestT = tMax;
    std::array<std::uint32_t, 128> stack{};
    int sp = 0;
    if (hitBox(m_nodes[0].bmin, m_nodes[0].bmax, o, invD, tMin, bestT) ==
        std::numeric_limits<float>::infinity()) {
        return std::nullopt;
    }
    stack[static_cast<std::size_t>(sp++)] = 0;
    while (sp > 0) {
        const Node& node = m_nodes[stack[static_cast<std::size_t>(--sp)]];
        if (node.count > 0) {
            for (std::uint32_t i = node.first; i < node.first + node.count; ++i) {
                const std::uint32_t tri = m_order[i];
                const float* p = pos.data() + std::size_t{tri} * 9;
                const Vec3 a{p[0], p[1], p[2]};
                const Vec3 e1 = Vec3{p[3], p[4], p[5]} - a;
                const Vec3 e2 = Vec3{p[6], p[7], p[8]} - a;
                // Möller–Trumbore, both sides.
                const Vec3 pv = cross(d, e2);
                const float det = dot(e1, pv);
                if (std::abs(det) < 1e-12f) {
                    continue;
                }
                const float invDet = 1.0f / det;
                const Vec3 tv = o - a;
                const float u = dot(tv, pv) * invDet;
                if (u < 0.0f || u > 1.0f) {
                    continue;
                }
                const Vec3 qv = cross(tv, e1);
                const float v = dot(d, qv) * invDet;
                if (v < 0.0f || u + v > 1.0f) {
                    continue;
                }
                const float t = dot(e2, qv) * invDet;
                if (t > tMin && t < bestT) {
                    // Slivers (near-zero area, e.g. at a sphere pole) give unreliable t and normals: skip
                    // them; their neighbors cover the same surface.
                    const Vec3 n = cross(e1, e2);
                    const float n2 = dot(n, n);
                    if (n2 <= 1e-10f * dot(e1, e1) * dot(e2, e2)) {
                        continue;
                    }
                    bestT = t;
                    best = RayHit{t, tri, n * (1.0f / std::sqrt(n2))};
                }
            }
            continue;
        }
        const Node& l = m_nodes[node.first];
        const Node& r = m_nodes[node.first + 1];
        const float tl = hitBox(l.bmin, l.bmax, o, invD, tMin, bestT);
        const float tr = hitBox(r.bmin, r.bmax, o, invD, tMin, bestT);
        const float inf = std::numeric_limits<float>::infinity();
        // Push the farther child first so the nearer one is visited first.
        if (tl < tr) {
            if (tr != inf && sp < 128) {
                stack[static_cast<std::size_t>(sp++)] = node.first + 1;
            }
            if (sp < 128) {
                stack[static_cast<std::size_t>(sp++)] = node.first;
            }
        } else {
            if (tl != inf && sp < 128) {
                stack[static_cast<std::size_t>(sp++)] = node.first;
            }
            if (tr != inf && sp < 128) {
                stack[static_cast<std::size_t>(sp++)] = node.first + 1;
            }
        }
    }
    return best;
}

std::shared_ptr<const Bvh> BvhCache::get(const std::shared_ptr<const Mesh>& mesh)
{
    if (!mesh) {
        return nullptr;
    }
    std::shared_future<std::shared_ptr<const Bvh>> future;
    std::promise<std::shared_ptr<const Bvh>> promise;
    bool builder = false;
    {
        std::lock_guard lock(m_mutex);
        auto it = m_entries.find(mesh.get());
        if (it != m_entries.end() && !it->second.mesh.expired() && it->second.mesh.lock() == mesh) {
            future = it->second.bvh;
        } else {
            future = promise.get_future().share();
            m_entries[mesh.get()] = Entry{mesh, future};
            builder = true;
        }
    }
    if (builder) {
        promise.set_value(std::make_shared<const Bvh>(mesh));
    }
    return future.get();
}

bool BvhCache::ready(const Mesh* mesh) const
{
    std::lock_guard lock(m_mutex);
    auto it = m_entries.find(mesh);
    return it != m_entries.end() && !it->second.mesh.expired() &&
           it->second.bvh.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

void BvhCache::prune()
{
    std::lock_guard lock(m_mutex);
    std::erase_if(m_entries, [](const auto& kv) { return kv.second.mesh.expired(); });
}

namespace {

// Closest point on triangle abc to p (Ericson, Real-Time Collision Detection 5.1.5).
Vec3 closestOnTriangle(Vec3 p, Vec3 a, Vec3 b, Vec3 c)
{
    const Vec3 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        return a;
    }
    const Vec3 bp = p - b;
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) {
        return b;
    }
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        return a + ab * (d1 / (d1 - d3));
    }
    const Vec3 cp = p - c;
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) {
        return c;
    }
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        return a + ac * (d2 / (d2 - d6));
    }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    }
    const float denom = 1.0f / (va + vb + vc);
    return a + ab * (vb * denom) + ac * (vc * denom);
}

float boxDistance2(Vec3 bmin, Vec3 bmax, Vec3 p)
{
    const float dx = std::max({bmin.x - p.x, 0.0f, p.x - bmax.x});
    const float dy = std::max({bmin.y - p.y, 0.0f, p.y - bmax.y});
    const float dz = std::max({bmin.z - p.z, 0.0f, p.z - bmax.z});
    return dx * dx + dy * dy + dz * dz;
}

} // namespace

std::optional<Vec3> Bvh::closestPoint(Vec3 p, float maxDist) const
{
    if (m_order.empty()) {
        return std::nullopt;
    }
    const auto& pos = m_mesh->positions();
    float best2 = maxDist * maxDist;
    std::optional<Vec3> best;
    std::array<std::uint32_t, 128> stack{};
    int sp = 0;
    stack[static_cast<std::size_t>(sp++)] = 0;
    while (sp > 0) {
        const Node& node = m_nodes[stack[static_cast<std::size_t>(--sp)]];
        if (boxDistance2(node.bmin, node.bmax, p) >= best2) {
            continue;
        }
        if (node.count > 0) {
            for (std::uint32_t i = node.first; i < node.first + node.count; ++i) {
                const float* t = pos.data() + std::size_t{m_order[i]} * 9;
                const Vec3 q = closestOnTriangle(p, {t[0], t[1], t[2]}, {t[3], t[4], t[5]}, {t[6], t[7], t[8]});
                const Vec3 d = q - p;
                const float d2 = dot(d, d);
                if (d2 < best2) {
                    best2 = d2;
                    best = q;
                }
            }
            continue;
        }
        const Node& l = m_nodes[node.first];
        const Node& r = m_nodes[node.first + 1];
        const float dl = boxDistance2(l.bmin, l.bmax, p), dr = boxDistance2(r.bmin, r.bmax, p);
        // Push the farther child first so the nearer one is visited first.
        const std::uint32_t nearer = dl <= dr ? node.first : node.first + 1;
        const std::uint32_t farther = dl <= dr ? node.first + 1 : node.first;
        if (std::max(dl, dr) < best2 && sp < 128) {
            stack[static_cast<std::size_t>(sp++)] = farther;
        }
        if (std::min(dl, dr) < best2 && sp < 128) {
            stack[static_cast<std::size_t>(sp++)] = nearer;
        }
    }
    return best;
}

} // namespace resintinker::core
