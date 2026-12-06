#include "resinforge/core/layerimage.hpp"

#include <algorithm>
#include <cstring>

namespace resinforge::core {

void LayerImage::push(std::uint8_t value, std::uint32_t length)
{
    if (length == 0) {
        return;
    }
    if (!m_runs.empty() && m_runs.back().value == value) {
        m_runs.back().length += length;
    } else {
        m_runs.push_back({value, length});
    }
}

void LayerImage::appendRow(std::span<const std::uint8_t> row)
{
    appendRow(row, 0, m_width);
}

void LayerImage::appendRow(std::span<const std::uint8_t> row, int xBegin, int xEnd)
{
    const int y = m_rowsAppended++;
    xBegin = std::clamp(xBegin, 0, m_width);
    xEnd = std::clamp(xEnd, xBegin, m_width);
    const std::size_t n = std::min<std::size_t>(row.size(), std::size_t(xEnd));
    push(0, std::uint32_t(xBegin));
    std::size_t x = std::size_t(xBegin);
    while (x < n) {
        const std::uint8_t v = row[x];
        std::size_t end = x + 1;
        while (end < n && row[end] == v) {
            ++end;
        }
        if (v != 0) {
            m_litSum += std::uint64_t(v) * (end - x);
            m_minX = std::min(m_minX, int(x));
            m_maxX = std::max(m_maxX, int(end) - 1);
            m_minY = std::min(m_minY, y);
            m_maxY = std::max(m_maxY, y);
        }
        push(v, std::uint32_t(end - x));
        x = end;
    }
    push(0, std::uint32_t(std::size_t(m_width) - std::max(n, std::size_t(xBegin))));
}

void LayerImage::appendDarkRows(int count)
{
    if (count > 0) {
        m_rowsAppended += count;
        push(0, std::uint32_t(count) * std::uint32_t(m_width));
    }
}

void LayerImage::decode(std::span<std::uint8_t> out) const
{
    std::size_t pos = 0;
    for (const LayerRun& r : m_runs) {
        const std::size_t len = std::min<std::size_t>(r.length, out.size() - pos);
        std::memset(out.data() + pos, r.value, len);
        pos += len;
        if (pos >= out.size()) {
            return;
        }
    }
    std::memset(out.data() + pos, 0, out.size() - pos);
}

std::uint8_t LayerImage::pixel(int x, int y) const
{
    std::uint64_t target = std::uint64_t(y) * std::uint64_t(m_width) + std::uint64_t(x);
    for (const LayerRun& r : m_runs) {
        if (target < r.length) {
            return r.value;
        }
        target -= r.length;
    }
    return 0;
}

} // namespace resinforge::core
