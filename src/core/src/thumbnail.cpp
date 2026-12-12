#include "resintinker/core/thumbnail.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace resintinker::core {
namespace {

Vec3 apply(const std::array<float, 12>& m, const float* p)
{
    return {m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3], m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7],
            m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11]};
}

} // namespace

RgbaImage renderThumbnail(std::span<const ThumbnailPart> parts, const ThumbnailOptions& o)
{
    RgbaImage out;
    out.width = std::max(1, o.width);
    out.height = std::max(1, o.height);
    out.pixels.assign(std::size_t(out.width) * std::size_t(out.height) * 4, 0);

    std::size_t total = 0;
    for (const auto& p : parts) {
        total += p.positions.size() / 9;
    }
    if (total == 0) {
        return out;
    }
    const std::size_t step =
        o.maxTriangles == 0 ? 1 : std::max<std::size_t>(1, (total + o.maxTriangles - 1) / o.maxTriangles);

    // View basis: looking along -dir, world Z up on screen.
    const Vec3 toEye = normalize(o.viewDirection);
    const Vec3 forward = -toEye;
    Vec3 right = cross(forward, Vec3{0, 0, 1});
    if (length(right) < 1e-6f) {
        right = {1, 0, 0};
    }
    right = normalize(right);
    const Vec3 up = cross(right, forward);
    const Vec3 light = normalize(toEye + up * 0.6f + right * -0.3f);

    // Project every drawn vertex once: screen x, y, depth (towards the eye is larger) and the triangle's shade.
    struct Projected
    {
        float x[3], y[3], z[3];
        float shade;
    };
    std::vector<Projected> tris;
    tris.reserve(total / step + parts.size());
    float minX = std::numeric_limits<float>::max(), minY = minX;
    float maxX = std::numeric_limits<float>::lowest(), maxY = maxX;
    for (const auto& part : parts) {
        const std::size_t n = part.positions.size() / 9;
        for (std::size_t t = 0; t < n; t += step) {
            const float* tri = part.positions.data() + t * 9;
            const Vec3 v[3] = {apply(part.transform, tri), apply(part.transform, tri + 3),
                               apply(part.transform, tri + 6)};
            const Vec3 nrm = cross(v[1] - v[0], v[2] - v[0]);
            const float len = length(nrm);
            if (len <= 0) {
                continue;
            }
            Projected pt{};
            pt.shade = 0.28f + 0.72f * std::abs(dot(nrm / len, light));
            for (int k = 0; k < 3; ++k) {
                pt.x[k] = dot(v[k], right);
                pt.y[k] = dot(v[k], up);
                pt.z[k] = dot(v[k], toEye);
                minX = std::min(minX, pt.x[k]), maxX = std::max(maxX, pt.x[k]);
                minY = std::min(minY, pt.y[k]), maxY = std::max(maxY, pt.y[k]);
            }
            tris.push_back(pt);
        }
    }
    if (tris.empty()) {
        return out;
    }

    // Supersampled buffers.
    constexpr int ss = 2;
    const int W = out.width * ss, H = out.height * ss;
    const float usableW = float(W) * (1 - 2 * o.margin), usableH = float(H) * (1 - 2 * o.margin);
    const float spanX = std::max(maxX - minX, 1e-6f), spanY = std::max(maxY - minY, 1e-6f);
    const float scale = std::min(usableW / spanX, usableH / spanY);
    const float offX = float(W) * 0.5f - (minX + maxX) * 0.5f * scale;
    const float offY = float(H) * 0.5f + (minY + maxY) * 0.5f * scale; // screen y grows downwards

    std::vector<float> depth(std::size_t(W) * std::size_t(H), std::numeric_limits<float>::lowest());
    std::vector<float> shade(std::size_t(W) * std::size_t(H), -1.0f);

    for (const Projected& pt : tris) {
        const float ax = offX + pt.x[0] * scale, ay = offY - pt.y[0] * scale, az = pt.z[0];
        const float bx = offX + pt.x[1] * scale, by = offY - pt.y[1] * scale, bz = pt.z[1];
        const float cx = offX + pt.x[2] * scale, cy = offY - pt.y[2] * scale, cz = pt.z[2];
        const float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
        if (std::abs(area) < 1e-12f) {
            continue;
        }
        // Pixel centers inside the triangle's bounding box.
        const int x0 = std::max(0, int(std::ceil(std::min({ax, bx, cx}) - 0.5f)));
        const int x1 = std::min(W - 1, int(std::floor(std::max({ax, bx, cx}) - 0.5f)));
        const int y0 = std::max(0, int(std::ceil(std::min({ay, by, cy}) - 0.5f)));
        const int y1 = std::min(H - 1, int(std::floor(std::max({ay, by, cy}) - 0.5f)));
        if (x0 > x1 || y0 > y1) {
            continue; // covers no pixel center
        }
        const float inv = 1.0f / area;
        for (int y = y0; y <= y1; ++y) {
            const float py = float(y) + 0.5f;
            for (int x = x0; x <= x1; ++x) {
                const float px = float(x) + 0.5f;
                const float w0 = ((bx - px) * (cy - py) - (by - py) * (cx - px)) * inv;
                const float w1 = ((cx - px) * (ay - py) - (cy - py) * (ax - px)) * inv;
                const float w2 = 1.0f - w0 - w1;
                if (w0 < 0 || w1 < 0 || w2 < 0) {
                    continue;
                }
                const float z = w0 * az + w1 * bz + w2 * cz;
                const std::size_t i = std::size_t(y) * std::size_t(W) + std::size_t(x);
                if (z > depth[i]) {
                    depth[i] = z;
                    shade[i] = pt.shade;
                }
            }
        }
    }

    // Box-filter down to the output size.
    for (int y = 0; y < out.height; ++y) {
        for (int x = 0; x < out.width; ++x) {
            float sum = 0;
            int covered = 0;
            for (int dy = 0; dy < ss; ++dy) {
                for (int dx = 0; dx < ss; ++dx) {
                    const float v = shade[std::size_t(y * ss + dy) * std::size_t(W) + std::size_t(x * ss + dx)];
                    if (v >= 0) {
                        sum += v;
                        ++covered;
                    }
                }
            }
            if (covered == 0) {
                continue;
            }
            const float s = sum / float(covered);
            std::uint8_t* px = out.pixels.data() + (std::size_t(y) * std::size_t(out.width) + std::size_t(x)) * 4;
            for (int ch = 0; ch < 3; ++ch) {
                px[ch] = std::uint8_t(std::clamp(o.color[std::size_t(ch)] * s * 255.0f + 0.5f, 0.0f, 255.0f));
            }
            px[3] = std::uint8_t(covered * 255 / (ss * ss));
        }
    }
    return out;
}

} // namespace resintinker::core
