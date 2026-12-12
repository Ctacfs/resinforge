#pragma once

// Test helpers: synthetic meshes and STL text, so no large binaries live in git.

#include "resintinker/core/mesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

namespace resintinker::test {

// UV sphere with at least `minTriangles` triangles (exact count is 2 * rings * segments).
inline core::Mesh makeSphere(std::size_t minTriangles, float radius = 20.0f)
{
    const auto n = static_cast<std::size_t>(std::ceil(std::sqrt(static_cast<double>(minTriangles) / 4.0)));
    const std::size_t rings = std::max<std::size_t>(n, 2);
    const std::size_t segments = std::max<std::size_t>(2 * n, 3);
    auto point = [&](std::size_t r, std::size_t s) {
        const float theta = core::kPi * static_cast<float>(r) / static_cast<float>(rings);
        const float phi = 2.0f * core::kPi * static_cast<float>(s % segments) / static_cast<float>(segments);
        return core::Vec3{radius * std::sin(theta) * std::cos(phi), radius * std::sin(theta) * std::sin(phi),
                          radius * std::cos(theta)};
    };
    std::vector<float> pos;
    pos.reserve(rings * segments * 18);
    auto push = [&](core::Vec3 v) {
        pos.push_back(v.x);
        pos.push_back(v.y);
        pos.push_back(v.z);
    };
    for (std::size_t r = 0; r < rings; ++r) {
        for (std::size_t s = 0; s < segments; ++s) {
            const auto a = point(r, s), b = point(r + 1, s), c = point(r + 1, s + 1), d = point(r, s + 1);
            push(a); push(b); push(c);
            push(a); push(c); push(d);
        }
    }
    return core::Mesh{std::move(pos)};
}

// Sphere with a box "handle" sticking out along +X: its bounding-box center is not a center of symmetry.
inline core::Mesh makeSphereWithHandle(std::size_t minTriangles, float radius = 20.0f)
{
    std::vector<float> pos = makeSphere(minTriangles, radius).positions();
    const float x0 = radius * 0.8f, x1 = radius * 1.8f, h = radius * 0.25f;
    const core::Vec3 v[8] = {{x0, -h, -h}, {x1, -h, -h}, {x1, h, -h}, {x0, h, -h},
                             {x0, -h, h},  {x1, -h, h},  {x1, h, h},  {x0, h, h}};
    const int quads[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {2, 3, 7, 6}, {1, 2, 6, 5}, {3, 0, 4, 7}};
    for (const auto& q : quads) {
        for (int i : {q[0], q[1], q[2], q[0], q[2], q[3]}) {
            pos.insert(pos.end(), {v[i].x, v[i].y, v[i].z});
        }
    }
    return core::Mesh{std::move(pos)};
}

// Axis-aligned box [min, max], outward-facing triangles (counter-clockwise seen from outside).
inline core::Mesh makeBox(core::Vec3 lo, core::Vec3 hi, bool inward = false)
{
    const core::Vec3 v[8] = {{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z},
                             {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}};
    const int quads[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {2, 3, 7, 6}, {1, 2, 6, 5}, {3, 0, 4, 7}};
    std::vector<float> pos;
    for (const auto& q : quads) {
        const int tri[6] = {q[0], q[1], q[2], q[0], q[2], q[3]};
        for (int k = 0; k < 6; ++k) {
            const int i = inward ? tri[(k / 3) * 3 + (2 - k % 3)] : tri[k];
            pos.insert(pos.end(), {v[i].x, v[i].y, v[i].z});
        }
    }
    return core::Mesh{std::move(pos)};
}

inline core::Mesh merge(const core::Mesh& a, const core::Mesh& b)
{
    std::vector<float> pos = a.positions();
    pos.insert(pos.end(), b.positions().begin(), b.positions().end());
    return core::Mesh{std::move(pos)};
}

inline core::Mesh makeTetrahedron()
{
    const core::Vec3 a{0, 0, 0}, b{10, 0, 0}, c{0, 10, 0}, d{0, 0, 10};
    std::vector<float> pos;
    for (auto [p, q, r] : {std::tuple{a, c, b}, std::tuple{a, b, d}, std::tuple{a, d, c}, std::tuple{b, c, d}}) {
        for (auto v : {p, q, r}) {
            pos.insert(pos.end(), {v.x, v.y, v.z});
        }
    }
    return core::Mesh{std::move(pos)};
}

inline std::string toAsciiStl(const core::Mesh& mesh, const std::string& eol = "\n")
{
    std::ostringstream out;
    out.precision(9);
    out << "solid test" << eol;
    const auto& p = mesh.positions();
    for (std::size_t i = 0; i < p.size(); i += 9) {
        out << "  facet normal 0 0 0" << eol << "    outer loop" << eol;
        for (std::size_t v = 0; v < 3; ++v) {
            out << "      vertex " << p[i + v * 3] << ' ' << p[i + v * 3 + 1] << ' ' << p[i + v * 3 + 2] << eol;
        }
        out << "    endloop" << eol << "  endfacet" << eol;
    }
    out << "endsolid test" << eol;
    return out.str();
}

} // namespace resintinker::test
