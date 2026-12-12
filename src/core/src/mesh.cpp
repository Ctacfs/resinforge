#include "resintinker/core/mesh.hpp"

#include <algorithm>
#include <utility>

namespace resintinker::core {

void Aabb::extend(Vec3 p)
{
    if (!valid) {
        min = max = p;
        valid = true;
        return;
    }
    min = {std::min(min.x, p.x), std::min(min.y, p.y), std::min(min.z, p.z)};
    max = {std::max(max.x, p.x), std::max(max.y, p.y), std::max(max.z, p.z)};
}

void Aabb::merge(const Aabb& other)
{
    if (other.valid) {
        extend(other.min);
        extend(other.max);
    }
}

Mesh::Mesh(std::vector<float> positions) : m_positions(std::move(positions))
{
    m_positions.resize(m_positions.size() / 9 * 9);
    recomputeBounds();
}

void Mesh::recomputeBounds()
{
    m_bounds = {};
    for (std::size_t i = 0; i + 2 < m_positions.size(); i += 3) {
        m_bounds.extend({m_positions[i], m_positions[i + 1], m_positions[i + 2]});
    }
}

void Mesh::translate(Vec3 offset)
{
    for (std::size_t i = 0; i + 2 < m_positions.size(); i += 3) {
        m_positions[i] += offset.x;
        m_positions[i + 1] += offset.y;
        m_positions[i + 2] += offset.z;
    }
    if (m_bounds.valid) {
        m_bounds.min += offset;
        m_bounds.max += offset;
    }
}

void Mesh::placeOnPlate()
{
    if (!m_bounds.valid) {
        return;
    }
    const Vec3 c = m_bounds.center();
    translate({-c.x, -c.y, -m_bounds.min.z});
}

} // namespace resintinker::core
