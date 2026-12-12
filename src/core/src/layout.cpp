#include "resintinker/core/layout.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace resintinker::core {

std::optional<Vec2d> findFreeSpot(Vec2d size, const std::vector<Rect>& occupied, const BuildVolume& volume,
                                  double spacing)
{
    const double halfW = volume.width / 2 - size.x / 2;
    const double halfD = volume.depth / 2 - size.y / 2;
    if (halfW < 0 || halfD < 0) {
        return std::nullopt; // larger than the plate
    }
    struct Candidate
    {
        double dist2;
        Vec2d c;
    };
    std::vector<Candidate> candidates;
    const int nx = static_cast<int>(std::floor(halfW));
    const int ny = static_cast<int>(std::floor(halfD));
    candidates.reserve(static_cast<std::size_t>(2 * nx + 1) * static_cast<std::size_t>(2 * ny + 1));
    for (int ix = -nx; ix <= nx; ++ix) {
        for (int iy = -ny; iy <= ny; ++iy) {
            const Vec2d c{static_cast<double>(ix), static_cast<double>(iy)};
            candidates.push_back({c.x * c.x + c.y * c.y, c});
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        if (a.dist2 != b.dist2) {
            return a.dist2 < b.dist2;
        }
        return a.c.x != b.c.x ? a.c.x < b.c.x : a.c.y < b.c.y; // deterministic order
    });
    for (const auto& cand : candidates) {
        const Rect r = Rect::centered(cand.c, size);
        const bool free = std::none_of(occupied.begin(), occupied.end(),
                                       [&](const Rect& o) { return r.overlaps(o, spacing); });
        if (free) {
            return cand.c;
        }
    }
    return std::nullopt;
}

std::vector<Vec2d> arrangeRows(const std::vector<Vec2d>& sizes, const BuildVolume& volume, double spacing)
{
    std::vector<Vec2d> centers(sizes.size());
    if (sizes.empty()) {
        return centers;
    }
    std::vector<std::size_t> order(sizes.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return sizes[a].y > sizes[b].y; });

    struct Row
    {
        std::vector<std::size_t> items;
        double width = 0; // sum of widths + inner spacing
        double depth = 0;
    };
    std::vector<Row> rows;
    const double usableWidth = volume.width - 2 * spacing;
    for (std::size_t i : order) {
        const double w = sizes[i].x;
        if (rows.empty() || (!rows.back().items.empty() && rows.back().width + spacing + w > usableWidth)) {
            rows.push_back({});
        }
        Row& row = rows.back();
        row.width += (row.items.empty() ? 0.0 : spacing) + w;
        row.depth = std::max(row.depth, sizes[i].y);
        row.items.push_back(i);
    }

    // Rows that fit into the plate depth are centered in Y; the rest continue beyond +Y.
    const double usableDepth = volume.depth - 2 * spacing;
    double fitDepth = 0;
    std::size_t fitting = 0;
    for (const Row& row : rows) {
        const double next = fitDepth + (fitting == 0 ? 0.0 : spacing) + row.depth;
        if (next > usableDepth && fitting > 0) {
            break;
        }
        fitDepth = next;
        ++fitting;
    }
    double y = -fitDepth / 2;
    for (std::size_t r = 0; r < rows.size(); ++r) {
        const Row& row = rows[r];
        double x = -row.width / 2;
        for (std::size_t i : row.items) {
            centers[i] = {x + sizes[i].x / 2, y + row.depth / 2};
            x += sizes[i].x + spacing;
        }
        y += row.depth + spacing;
    }
    return centers;
}

} // namespace resintinker::core
