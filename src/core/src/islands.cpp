#include "resintinker/core/islands.hpp"

#include <algorithm>
#include <atomic>
#include <numeric>
#include <thread>

namespace resintinker::core {

namespace {

struct Segment
{
    int y;
    int x0; // inclusive
    int x1; // exclusive
};

// Lit segments of a layer, row by row (rows ascending, x ascending within a row).
std::vector<Segment> litSegments(const LayerImage& image, std::uint8_t threshold)
{
    std::vector<Segment> out;
    if (image.empty()) {
        return out;
    }
    const int width = image.width();
    std::uint64_t pos = 0;
    for (const LayerRun& run : image.runs()) {
        const std::uint64_t end = pos + run.length;
        if (run.value >= threshold) {
            // A run can span several rows.
            std::uint64_t p = pos;
            while (p < end) {
                const int y = static_cast<int>(p / std::uint64_t(width));
                const int x = static_cast<int>(p % std::uint64_t(width));
                const std::uint64_t rowEnd = std::uint64_t(y + 1) * std::uint64_t(width);
                const std::uint64_t segEnd = std::min(end, rowEnd);
                const int x1 = x + static_cast<int>(segEnd - p);
                if (!out.empty() && out.back().y == y && out.back().x1 == x) {
                    out.back().x1 = x1; // neighbouring lit runs with different values
                } else {
                    out.push_back({y, x, x1});
                }
                p = segEnd;
            }
        }
        pos = end;
    }
    return out;
}

// Index of the first segment of each row in [0, height] (row offsets), for segments sorted by row.
std::vector<std::uint32_t> rowIndex(const std::vector<Segment>& segs, int height)
{
    std::vector<std::uint32_t> first(std::size_t(height) + 1, 0);
    for (const Segment& s : segs) {
        ++first[std::size_t(s.y) + 1];
    }
    std::partial_sum(first.begin(), first.end(), first.begin());
    return first;
}

struct UnionFind
{
    std::vector<std::uint32_t> parent;
    explicit UnionFind(std::size_t n) : parent(n) { std::iota(parent.begin(), parent.end(), 0u); }
    std::uint32_t find(std::uint32_t a)
    {
        while (parent[a] != a) {
            parent[a] = parent[parent[a]];
            a = parent[a];
        }
        return a;
    }
    void unite(std::uint32_t a, std::uint32_t b)
    {
        a = find(a);
        b = find(b);
        if (a != b) {
            parent[std::max(a, b)] = std::min(a, b);
        }
    }
};

bool overlaps(const Segment& a, const Segment& b)
{
    return a.x0 < b.x1 && b.x0 < a.x1;
}

std::vector<Island> layerIslands(const SliceResult& slice, int layer, const std::vector<Segment>& cur,
                                 const std::vector<Segment>& prev, const IslandOptions& o)
{
    std::vector<Island> out;
    if (cur.empty()) {
        return out;
    }
    const int h = slice.height;
    const auto curRows = rowIndex(cur, h);
    const auto prevRows = rowIndex(prev, h);
    UnionFind uf(cur.size());
    // Join segments of adjacent rows that overlap in x (4-connectivity). Two pointers per row pair.
    for (int y = 1; y < h; ++y) {
        std::uint32_t i = curRows[std::size_t(y - 1)], ie = curRows[std::size_t(y)];
        std::uint32_t j = curRows[std::size_t(y)], je = curRows[std::size_t(y) + 1];
        while (i < ie && j < je) {
            if (overlaps(cur[i], cur[j])) {
                uf.unite(i, j);
            }
            if (cur[i].x1 < cur[j].x1) {
                ++i;
            } else {
                ++j;
            }
        }
    }
    // Supported components: any segment overlapping a lit segment of the previous layer in the same row.
    std::vector<char> supported(cur.size(), 0);
    for (int y = 0; y < h; ++y) {
        std::uint32_t i = curRows[std::size_t(y)], ie = curRows[std::size_t(y) + 1];
        std::uint32_t j = prevRows[std::size_t(y)], je = prevRows[std::size_t(y) + 1];
        while (i < ie && j < je) {
            if (overlaps(cur[i], prev[j])) {
                supported[uf.find(i)] = 1;
            }
            if (cur[i].x1 < prev[j].x1) {
                ++i;
            } else {
                ++j;
            }
        }
    }
    struct Acc
    {
        std::int64_t pixels = 0;
        double sx = 0, sy = 0;
    };
    std::vector<Acc> acc(cur.size());
    for (std::uint32_t i = 0; i < cur.size(); ++i) {
        const std::uint32_t r = uf.find(i);
        if (supported[r]) {
            continue;
        }
        const Segment& s = cur[i];
        const int n = s.x1 - s.x0;
        acc[r].pixels += n;
        acc[r].sx += (double(s.x0) + double(s.x1)) * 0.5 * n; // sum of pixel x (pixel centers at x + 0.5)
        acc[r].sy += (double(s.y) + 0.5) * n;
    }
    const double pw = slice.pixelWidthMm, pd = slice.pixelDepthMm;
    const double halfW = slice.width * pw * 0.5, halfD = slice.height * pd * 0.5;
    for (std::uint32_t r = 0; r < cur.size(); ++r) {
        if (uf.parent[r] != r || supported[r] || acc[r].pixels < o.minPixels) {
            continue;
        }
        Island isl;
        isl.layer = layer;
        isl.z = (layer + 0.5) * slice.layerHeightMm;
        isl.pixels = static_cast<int>(acc[r].pixels);
        isl.areaMm2 = double(acc[r].pixels) * pw * pd;
        const double cx = acc[r].sx / double(acc[r].pixels);
        const double cy = acc[r].sy / double(acc[r].pixels);
        isl.center = {cx * pw - halfW, cy * pd - halfD, isl.z};
        out.push_back(isl);
    }
    return out;
}

} // namespace

std::vector<Island> findIslands(const SliceResult& slice, const IslandOptions& options, std::stop_token stop)
{
    const int layers = static_cast<int>(slice.layers.size());
    if (layers < 2 || slice.width <= 0 || slice.height <= 0) {
        return {};
    }
    const int threads =
        options.threads > 0 ? options.threads : int(std::max(1u, std::thread::hardware_concurrency()));
    // Pass 1: lit segments per layer. Pass 2: islands of layer i from segments of i and i - 1.
    std::vector<std::vector<Segment>> segs(static_cast<std::size_t>(layers));
    std::vector<std::vector<Island>> perLayer(static_cast<std::size_t>(layers));
    std::atomic<int> next{0};
    std::atomic<bool> stopped{false};
    auto run = [&](auto&& body) {
        next = 0;
        std::vector<std::jthread> pool;
        for (int t = 0; t < threads; ++t) {
            pool.emplace_back([&] {
                for (int i = next++; i < layers; i = next++) {
                    if (stop.stop_requested()) {
                        stopped = true;
                        return;
                    }
                    body(i);
                }
            });
        }
    };
    run([&](int i) { segs[std::size_t(i)] = litSegments(slice.layers[std::size_t(i)], options.threshold); });
    if (stopped) {
        return {};
    }
    run([&](int i) {
        if (i > 0) {
            perLayer[std::size_t(i)] =
                layerIslands(slice, i, segs[std::size_t(i)], segs[std::size_t(i) - 1], options);
        }
    });
    if (stopped) {
        return {};
    }
    std::vector<Island> out;
    for (auto& l : perLayer) {
        std::sort(l.begin(), l.end(),
                  [](const Island& a, const Island& b) { return a.center.x < b.center.x; });
        out.insert(out.end(), l.begin(), l.end());
    }
    return out;
}

} // namespace resintinker::core
