#pragma once

#include "resintinker/core/math.hpp"

#include <cstddef>
#include <vector>

namespace resintinker::core {

struct Aabb
{
    Vec3 min{};
    Vec3 max{};
    bool valid = false;

    void extend(Vec3 p);
    [[nodiscard]] Vec3 center() const { return (min + max) * 0.5f; }
    [[nodiscard]] Vec3 size() const { return max - min; }
    // Radius of the bounding sphere centered at center().
    [[nodiscard]] float radius() const { return length(size()) * 0.5f; }
    void merge(const Aabb& other);
};

// Non-indexed triangle soup: 9 floats (3 vertices x XYZ) per triangle, in millimeters.
class Mesh
{
public:
    Mesh() = default;
    explicit Mesh(std::vector<float> positions);

    [[nodiscard]] std::size_t triangleCount() const { return m_positions.size() / 9; }
    [[nodiscard]] bool empty() const { return m_positions.empty(); }
    [[nodiscard]] const std::vector<float>& positions() const { return m_positions; }
    [[nodiscard]] const Aabb& bounds() const { return m_bounds; }

    void translate(Vec3 offset);
    // Centers the mesh over the origin in XY and puts its lowest point at Z = 0.
    void placeOnPlate();

private:
    void recomputeBounds();

    std::vector<float> m_positions;
    Aabb m_bounds;
};

} // namespace resintinker::core
