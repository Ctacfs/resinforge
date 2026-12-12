#include "resintinker/core/layerimage.hpp"

#include <algorithm>
#include <cstring>

namespace resintinker::core {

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

void LayerImage::appendRun(std::uint8_t value, std::uint64_t length)
{
    const std::uint64_t width = std::uint64_t(m_width);
    std::uint64_t pos = m_appendPos;
    m_appendPos += length;
    while (length > 0) {
        const std::uint32_t part = std::uint32_t(std::min<std::uint64_t>(length, 0xFFFFFFFFu));
        push(value, part);
        length -= part;
    }
    if (value == 0 || m_appendPos == pos) {
        return;
    }
    const std::uint64_t last = m_appendPos - 1;
    m_litSum += std::uint64_t(value) * (m_appendPos - pos);
    const int y0 = int(pos / width), y1 = int(last / width);
    m_minY = std::min(m_minY, y0);
    m_maxY = std::max(m_maxY, y1);
    if (y0 == y1) {
        m_minX = std::min(m_minX, int(pos % width));
        m_maxX = std::max(m_maxX, int(last % width));
    } else {
        m_minX = 0; // spans rows: the row ends are lit
        m_maxX = m_width - 1;
    }
}

template <typename Op>
LayerImage LayerImage::combine(const LayerImage& a, const LayerImage& b, Op op)
{
    LayerImage out(a.m_width, a.m_height);
    const std::uint64_t total = std::uint64_t(a.m_width) * std::uint64_t(a.m_height);
    std::size_t ia = 0, ib = 0;
    std::uint64_t leftA = a.m_runs.empty() ? 0 : a.m_runs[0].length;
    std::uint64_t leftB = b.m_runs.empty() ? 0 : b.m_runs[0].length;
    std::uint64_t pos = 0;
    std::uint8_t curValue = 0;
    std::uint64_t curLength = 0;
    while (pos < total) {
        const std::uint8_t va = ia < a.m_runs.size() ? a.m_runs[ia].value : 0;
        const std::uint8_t vb = ib < b.m_runs.size() ? b.m_runs[ib].value : 0;
        std::uint64_t step = total - pos;
        if (ia < a.m_runs.size()) {
            step = std::min(step, leftA);
        }
        if (ib < b.m_runs.size()) {
            step = std::min(step, leftB);
        }
        const std::uint8_t v = op(va, vb);
        if (v == curValue) {
            curLength += step;
        } else {
            out.appendRun(curValue, curLength);
            curValue = v;
            curLength = step;
        }
        pos += step;
        if (ia < a.m_runs.size() && (leftA -= step) == 0 && ++ia < a.m_runs.size()) {
            leftA = a.m_runs[ia].length;
        }
        if (ib < b.m_runs.size() && (leftB -= step) == 0 && ++ib < b.m_runs.size()) {
            leftB = b.m_runs[ib].length;
        }
    }
    out.appendRun(curValue, curLength);
    out.m_rowsAppended = out.m_height;
    out.shrink();
    return out;
}

LayerImage LayerImage::maxOf(const LayerImage& a, const LayerImage& b)
{
    return combine(a, b, [](std::uint8_t va, std::uint8_t vb) { return std::max(va, vb); });
}

LayerImage LayerImage::minusOf(const LayerImage& a, const LayerImage& b)
{
    return combine(a, b, [](std::uint8_t va, std::uint8_t vb) { return std::min(va, std::uint8_t(255 - vb)); });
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

} // namespace resintinker::core
