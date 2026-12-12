#pragma once

// Plate layout helpers: free spot for a new model and row ("shelf") arrangement. Footprints are
// axis-aligned rectangles in plate coordinates (origin at the plate center).

#include "resintinker/core/mathd.hpp"
#include "resintinker/core/placement.hpp"

#include <optional>
#include <vector>

namespace resintinker::core {

struct Rect
{
    Vec2d min{};
    Vec2d max{};

    [[nodiscard]] static Rect centered(Vec2d center, Vec2d size)
    {
        return {{center.x - size.x / 2, center.y - size.y / 2}, {center.x + size.x / 2, center.y + size.y / 2}};
    }
    [[nodiscard]] bool overlaps(const Rect& o, double gap = 0.0) const
    {
        return min.x < o.max.x + gap && o.min.x < max.x + gap && min.y < o.max.y + gap && o.min.y < max.y + gap;
    }
};

// Center closest to the plate center (1 mm grid) where a footprint of `size` lies on the plate and
// keeps at least `spacing` from every rectangle in `occupied`. nullopt when there is no such spot.
std::optional<Vec2d> findFreeSpot(Vec2d size, const std::vector<Rect>& occupied, const BuildVolume& volume,
                                  double spacing);

// Row arrangement: returns one center per footprint size (same order as `sizes`). Rows are filled
// left to right in order of decreasing depth, with `spacing` between footprints and to the plate edge;
// each row is centered in X, the rows that fit are centered in Y, rows that do not fit continue beyond
// the far (+Y) edge.
std::vector<Vec2d> arrangeRows(const std::vector<Vec2d>& sizes, const BuildVolume& volume, double spacing);

} // namespace resintinker::core
