#pragma once

// Section of a mesh by a horizontal plane (the cursor section of the viewport): line segments in world space
// and the enclosed area. Qt-free.

#include "resintinker/core/mathd.hpp"
#include "resintinker/core/mesh.hpp"

#include <vector>

namespace resintinker::core {

// One segment of a section outline (world coordinates, z = the plane), oriented with the material on its left
// (outer outlines counter-clockwise, holes clockwise seen from above) for closed outward-wound meshes.
struct ContourSegment
{
    Vec3d a, b;
};

// Segments of `mesh` (world = linear * local + translation) cut by the plane Z = z (appended to `out`).
void sliceContours(const Mesh& mesh, const Mat3d& linear, const Vec3d& translation, double z,
                   std::vector<ContourSegment>& out);

// Area enclosed by oriented segments (mm²): outer outlines minus holes (shoelace sum).
double contourArea(const std::vector<ContourSegment>& segments);

} // namespace resintinker::core
