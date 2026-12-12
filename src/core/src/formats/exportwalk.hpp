#pragma once

// Internal: walks a sliced layer in a printer file's pixel order, shared by the format writers.
//
// Image convention (as PrusaSlicer's SLA rasters): the file image is the plate seen from above with row 0 at the
// maximum Y; printer "mirror X/Y" flips it further. Sliced layers have row 0 at minimum Y.

#include "resintinker/core/layerimage.hpp"
#include "resintinker/core/printer.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace resintinker::core::formats::detail {

struct ExportTransform
{
    bool flipRows = true; // output row r = source row (h-1-r)
    bool flipCols = false; // output column c = source column (w-1-c)
    bool portrait = false; // output is the source rotated 90° (h wide, w tall)
};

inline ExportTransform exportTransform(const PrinterProfile& printer)
{
    return {!printer.mirrorY, printer.mirrorX, printer.orientation == ImageOrientation::Portrait};
}

// Calls feed(value, count) for consecutive pixels of the output image, row by row (8-bit values; runs of the same
// value may be split at row ends).
template <class Feed>
void walkLayer(const LayerImage& layer, const ExportTransform& t, Feed&& feed)
{
    const int w = layer.width(), h = layer.height();
    if (t.portrait) {
        // Rare path: decode, rotate (transpose + flips).
        std::vector<std::uint8_t> src(std::size_t(w) * std::size_t(h));
        layer.decode(src);
        for (int oy = 0; oy < w; ++oy) {
            for (int ox = 0; ox < h; ++ox) {
                int sx = oy, sy = ox;
                if (t.flipCols) {
                    sx = w - 1 - sx;
                }
                if (t.flipRows) {
                    sy = h - 1 - sy;
                }
                feed(src[std::size_t(sy) * std::size_t(w) + std::size_t(sx)], 1u);
            }
        }
        return;
    }
    struct RowStart
    {
        std::uint32_t run, offset;
    };
    const auto& runs = layer.runs();
    std::vector<RowStart> starts(std::size_t(h) + 1);
    {
        std::uint32_t ri = 0;
        std::uint64_t runBegin = 0;
        for (int y = 0; y <= h; ++y) {
            const std::uint64_t target = std::uint64_t(y) * std::uint64_t(w);
            while (ri < runs.size() && runBegin + runs[ri].length <= target) {
                runBegin += runs[ri].length;
                ++ri;
            }
            starts[std::size_t(y)] = {ri, std::uint32_t(target - runBegin)};
        }
    }
    std::vector<std::pair<std::uint8_t, std::uint32_t>> rowRuns;
    for (int oy = 0; oy < h; ++oy) {
        const int sy = t.flipRows ? h - 1 - oy : oy;
        std::uint32_t ri = starts[std::size_t(sy)].run, off = starts[std::size_t(sy)].offset;
        std::uint32_t left = std::uint32_t(w);
        if (!t.flipCols) {
            while (left > 0 && ri < runs.size()) {
                const std::uint32_t n = std::min(left, runs[ri].length - off);
                feed(runs[ri].value, n);
                left -= n;
                off = 0;
                ++ri;
            }
            if (left > 0) {
                feed(std::uint8_t(0), left);
            }
            continue;
        }
        rowRuns.clear();
        while (left > 0 && ri < runs.size()) {
            const std::uint32_t n = std::min(left, runs[ri].length - off);
            rowRuns.emplace_back(runs[ri].value, n);
            left -= n;
            off = 0;
            ++ri;
        }
        if (left > 0) {
            feed(std::uint8_t(0), left);
        }
        for (auto it = rowRuns.rbegin(); it != rowRuns.rend(); ++it) {
            feed(it->first, it->second);
        }
    }
}

} // namespace resintinker::core::formats::detail
