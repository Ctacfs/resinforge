#pragma once

// CPU preview renderer for the Home screen: placed triangle soups → an RGBA image (orthographic view from the
// viewport's default direction, z-buffer, two-sided Lambert shading, transparent background, 2×2 supersampling).
// Qt-free, single-threaded (callers run it on a worker).

#include "resintinker/core/math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace resintinker::core {

struct RgbaImage
{
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels; // RGBA, rows top to bottom; premultiplied is not used (straight alpha)
};

// One triangle soup (9 floats per triangle, mm) with an affine transform: row-major 3×4 (linear | translation).
struct ThumbnailPart
{
    std::span<const float> positions;
    std::array<float, 12> transform{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
};

struct ThumbnailOptions
{
    int width = 256;
    int height = 192;
    Vec3 viewDirection{-0.55f, -1.0f, 0.75f}; // target → eye, as the viewport's default camera
    std::array<float, 3> color{0.70f, 0.73f, 0.78f};
    // Above this many triangles in total, every n-th triangle is drawn; 0 = all. Skipping triangles leaves holes
    // in dense surfaces, so previews draw everything (on a worker thread).
    std::size_t maxTriangles = 0;
    float margin = 0.06f; // of the image size, on each side
};

// Renders the parts; an empty input gives a fully transparent image.
RgbaImage renderThumbnail(std::span<const ThumbnailPart> parts, const ThumbnailOptions& options = {});

} // namespace resintinker::core
