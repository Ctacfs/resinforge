#pragma once

// One sliced layer: a greyscale image stored as runs of (value, length) over the row-major pixels.

#include <cstdint>
#include <span>
#include <vector>

namespace resintinker::core {

struct LayerRun
{
    std::uint8_t value;
    std::uint32_t length;
};

class LayerImage
{
public:
    LayerImage() = default;
    LayerImage(int width, int height) : m_width(width), m_height(height) {}

    [[nodiscard]] int width() const { return m_width; }
    [[nodiscard]] int height() const { return m_height; }
    [[nodiscard]] const std::vector<LayerRun>& runs() const { return m_runs; }
    // Sum of pixel values / 255: lit area in pixels (fractional with anti-aliasing).
    [[nodiscard]] double litPixels() const { return static_cast<double>(m_litSum) / 255.0; }
    // Bounding box of lit pixels (inclusive); empty when nothing is lit.
    [[nodiscard]] bool empty() const { return m_maxX < m_minX; }
    [[nodiscard]] int minX() const { return m_minX; }
    [[nodiscard]] int minY() const { return m_minY; }
    [[nodiscard]] int maxX() const { return m_maxX; }
    [[nodiscard]] int maxY() const { return m_maxY; }
    [[nodiscard]] std::size_t memoryBytes() const
    {
        return m_runs.capacity() * sizeof(LayerRun) + sizeof(*this);
    }

    // Appends the next image row (rows must be appended in order, each `width` values).
    void appendRow(std::span<const std::uint8_t> row);
    // Same, but only row[xBegin, xEnd) may be non-zero (the rest is known to be dark): cost ~ the range.
    void appendRow(std::span<const std::uint8_t> row, int xBegin, int xEnd);
    // Appends `count` fully dark rows.
    void appendDarkRows(int count);
    void shrink() { m_runs.shrink_to_fit(); }

    // Per-pixel maximum of two images of the same size (union of coverage); linear in their runs.
    static LayerImage maxOf(const LayerImage& a, const LayerImage& b);
    // Per-pixel min(a, 255 - b): `a` with the coverage of `b` removed; linear in their runs.
    static LayerImage minusOf(const LayerImage& a, const LayerImage& b);

    // Writes the whole image into `out` (width × height bytes, row-major).
    void decode(std::span<std::uint8_t> out) const;
    [[nodiscard]] std::uint8_t pixel(int x, int y) const; // slow; for tests

private:
    void push(std::uint8_t value, std::uint32_t length);
    template <typename Op>
    static LayerImage combine(const LayerImage& a, const LayerImage& b, Op op);
    // Appends a run at the current position, keeping the lit statistics (any length, may span rows).
    void appendRun(std::uint8_t value, std::uint64_t length);

    int m_width = 0;
    int m_height = 0;
    int m_rowsAppended = 0;
    std::uint64_t m_appendPos = 0; // appendRun position
    std::vector<LayerRun> m_runs;
    std::uint64_t m_litSum = 0;
    int m_minX = 1 << 30, m_minY = 1 << 30, m_maxX = -1, m_maxY = -1;
};

} // namespace resintinker::core
