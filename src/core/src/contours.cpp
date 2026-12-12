#include "resintinker/core/contours.hpp"

namespace resintinker::core {

void sliceContours(const Mesh& mesh, const Mat3d& L, const Vec3d& t, double z, std::vector<ContourSegment>& out)
{
    const auto& pos = mesh.positions();
    const double det = L.m[0][0] * (L.m[1][1] * L.m[2][2] - L.m[1][2] * L.m[2][1]) -
                       L.m[0][1] * (L.m[1][0] * L.m[2][2] - L.m[1][2] * L.m[2][0]) +
                       L.m[0][2] * (L.m[1][0] * L.m[2][1] - L.m[1][1] * L.m[2][0]);
    const bool mirrored = det < 0; // the winding flips
    const Vec3d zr{L.m[2][0], L.m[2][1], L.m[2][2]};
    for (std::size_t i = 0; i + 8 < pos.size(); i += 9) {
        const float* p = pos.data() + i;
        double zs[3];
        int above = 0;
        for (int k = 0; k < 3; ++k) {
            zs[k] = zr.x * p[3 * k] + zr.y * p[3 * k + 1] + zr.z * p[3 * k + 2] + t.z;
            above += zs[k] > z ? 1 : 0;
        }
        if (above == 0 || above == 3) {
            continue;
        }
        Vec3d w[3];
        for (int k = 0; k < 3; ++k) {
            w[k] = L * Vec3d{p[3 * k], p[3 * k + 1], p[3 * k + 2]} + t;
        }
        Vec3d pts[2];
        int n = 0;
        for (int k = 0; k < 3 && n < 2; ++k) {
            const int j = (k + 1) % 3;
            if ((zs[k] > z) != (zs[j] > z)) {
                const double s = (z - zs[k]) / (zs[j] - zs[k]);
                pts[n++] = w[k] + (w[j] - w[k]) * s;
            }
        }
        if (n < 2) {
            continue;
        }
        Vec3d nrm = cross(w[1] - w[0], w[2] - w[0]);
        if (mirrored) {
            nrm = nrm * -1.0;
        }
        const Vec3d d = pts[1] - pts[0];
        // Outward normal on the right of the direction: material on the left.
        if (d.y * nrm.x - d.x * nrm.y < 0) {
            std::swap(pts[0], pts[1]);
        }
        out.push_back({pts[0], pts[1]});
    }
}

double contourArea(const std::vector<ContourSegment>& segments)
{
    double sum = 0;
    for (const ContourSegment& s : segments) {
        sum += s.a.x * s.b.y - s.b.x * s.a.y;
    }
    return 0.5 * sum;
}

} // namespace resintinker::core
