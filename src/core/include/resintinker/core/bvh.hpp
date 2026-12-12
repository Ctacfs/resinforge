#pragma once

// Bounding volume hierarchy over a mesh's triangles for nearest-hit ray casts (support placement, normals,
// blocked paths). Binned SAH build; iterative traversal. Qt-free.

#include "resintinker/core/mesh.hpp"

#include <cstdint>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace resintinker::core {

struct RayHit
{
    float t = 0; // ray parameter: point = origin + t * dir
    std::uint32_t triangle = 0;
    Vec3 normal; // unit geometric normal of the hit triangle (winding order, outward for closed meshes)
};

class Bvh
{
public:
    explicit Bvh(std::shared_ptr<const Mesh> mesh);

    // Nearest hit with tMin < t < tMax; `dir` does not need to be normalized (t is in units of |dir|).
    [[nodiscard]] std::optional<RayHit> intersect(Vec3 origin, Vec3 dir, float tMin = 0.0f,
                                                  float tMax = 3.0e38f) const;
    // Nearest surface point to p if it is closer than maxDist (mesh coordinates).
    [[nodiscard]] std::optional<Vec3> closestPoint(Vec3 p, float maxDist) const;
    [[nodiscard]] const Mesh& mesh() const { return *m_mesh; }
    [[nodiscard]] std::size_t nodeCount() const { return m_nodes.size(); }

private:
    struct Node
    {
        Vec3 bmin;
        std::uint32_t first = 0; // leaf: first index into m_order; inner: index of the left child
        Vec3 bmax;
        std::uint32_t count = 0; // leaf: triangle count; inner: 0 (right child = left + 1)
    };

    void build();
    std::shared_ptr<const Mesh> m_mesh;
    std::vector<Node> m_nodes;
    std::vector<std::uint32_t> m_order;
};

// Shares one BVH per mesh (duplicates share meshes); thread-safe. `get` builds on first use (blocking the
// caller); `ready` tells whether that would block.
class BvhCache
{
public:
    std::shared_ptr<const Bvh> get(const std::shared_ptr<const Mesh>& mesh);
    [[nodiscard]] bool ready(const Mesh* mesh) const;
    // Drops entries whose mesh is gone.
    void prune();

private:
    struct Entry
    {
        std::weak_ptr<const Mesh> mesh;
        std::shared_future<std::shared_ptr<const Bvh>> bvh;
    };
    mutable std::mutex m_mutex;
    std::unordered_map<const Mesh*, Entry> m_entries;
};

} // namespace resintinker::core
