// Anycubic Photon Workshop file writer/reader. Ported from UVtools' AnycubicFile.cs (AGPL-3.0-or-later);
// see the header for the reference and the image convention.

#include "resinforge/core/formats/anycubic.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <thread>

namespace resinforge::core::anycubic {
namespace {

static_assert(std::numeric_limits<float>::is_iec559, "IEEE-754 floats required");

constexpr std::uint32_t kVersion515 = 515;
constexpr std::uint32_t kVersion516 = 516;
constexpr std::uint32_t kVersion517 = 517;
constexpr std::uint32_t kVersion518 = 518;
constexpr std::size_t kMarkSize = 12;
constexpr std::size_t kTableBase = kMarkSize + 4;
constexpr int kRle4Limit = 0xfff;

// Little-endian writer over a byte vector with patching.
class Writer
{
public:
    explicit Writer(std::vector<std::uint8_t>& out) : m_out(out) {}
    std::size_t pos() const { return m_out.size(); }
    void u32(std::uint32_t v)
    {
        for (int i = 0; i < 4; ++i) {
            m_out.push_back(std::uint8_t(v >> (8 * i)));
        }
    }
    void u16(std::uint16_t v)
    {
        m_out.push_back(std::uint8_t(v));
        m_out.push_back(std::uint8_t(v >> 8));
    }
    void f32(double v) { u32(std::bit_cast<std::uint32_t>(float(v))); }
    // Zero-terminated, zero-padded fixed-length string.
    void str(std::string_view s, std::size_t length)
    {
        const std::size_t n = std::min(s.size(), length - 1);
        m_out.insert(m_out.end(), s.begin(), s.begin() + std::ptrdiff_t(n));
        m_out.insert(m_out.end(), length - n, 0);
    }
    void bytes(const std::uint8_t* p, std::size_t n) { m_out.insert(m_out.end(), p, p + n); }
    void zeros(std::size_t n) { m_out.insert(m_out.end(), n, 0); }
    void patchU32(std::size_t at, std::uint32_t v)
    {
        for (int i = 0; i < 4; ++i) {
            m_out[at + std::size_t(i)] = std::uint8_t(v >> (8 * i));
        }
    }

private:
    std::vector<std::uint8_t>& m_out;
};

class Reader
{
public:
    Reader(const std::vector<std::uint8_t>& d, std::size_t at) : m_d(d), m_pos(at) {}
    bool ok() const { return m_ok; }
    std::size_t pos() const { return m_pos; }
    std::uint32_t u32()
    {
        if (!need(4)) {
            return 0;
        }
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            v |= std::uint32_t(m_d[m_pos + std::size_t(i)]) << (8 * i);
        }
        m_pos += 4;
        return v;
    }
    std::uint16_t u16()
    {
        if (!need(2)) {
            return 0;
        }
        const auto v = std::uint16_t(m_d[m_pos] | (m_d[m_pos + 1] << 8));
        m_pos += 2;
        return v;
    }
    float f32() { return std::bit_cast<float>(u32()); }
    std::string str(std::size_t length)
    {
        if (!need(length)) {
            return {};
        }
        const auto* p = reinterpret_cast<const char*>(m_d.data() + m_pos);
        m_pos += length;
        return std::string(p, strnlen(p, length));
    }
    void skip(std::size_t n)
    {
        if (need(n)) {
            m_pos += n;
        }
    }

private:
    bool need(std::size_t n)
    {
        if (m_pos + n > m_d.size()) {
            m_ok = false;
            return false;
        }
        return true;
    }
    const std::vector<std::uint8_t>& m_d;
    std::size_t m_pos;
    bool m_ok = true;
};

// PW0 run emitter (UVtools EncodePW0/PutReps): colours 0 and 15 use 2-byte runs (12-bit length), the
// others 1-byte runs (4-bit length). Consecutive runs of the same colour are merged.
class Pw0Encoder
{
public:
    explicit Pw0Encoder(std::vector<std::uint8_t>& out) : m_out(out) {}
    void feed(int colour, std::uint32_t count)
    {
        if (count == 0) {
            return;
        }
        if (colour == m_last) {
            m_reps += count;
            return;
        }
        flush();
        m_last = colour;
        m_reps = count;
    }
    void flush()
    {
        while (m_reps > 0) {
            std::uint32_t done = m_reps;
            if (m_last == 0 || m_last == 0xf) {
                done = std::min<std::uint32_t>(done, kRle4Limit);
                const auto more = std::uint16_t(done | (std::uint32_t(m_last) << 12));
                m_out.push_back(std::uint8_t(more >> 8));
                m_out.push_back(std::uint8_t(more));
            } else {
                done = std::min<std::uint32_t>(done, 0xf);
                m_out.push_back(std::uint8_t(done | (std::uint32_t(m_last) << 4)));
            }
            m_reps -= done;
        }
    }

private:
    std::vector<std::uint8_t>& m_out;
    int m_last = -1;
    std::uint32_t m_reps = 0;
};

struct EncodedLayer
{
    std::vector<std::uint8_t> data;
    std::uint32_t nonZero = 0;
};

// Encodes one sliced layer into PW0 with the export transform. flipRows: output row r = source row
// (h-1-r); flipCols: output column c = source column (w-1-c). Portrait: output is the source rotated 90°.
EncodedLayer encodeLayer(const LayerImage& layer, bool flipRows, bool flipCols, bool portrait)
{
    EncodedLayer out;
    const int w = layer.width(), h = layer.height();
    // Non-zero pixels of the file image (after the 16-level quantization), as UVtools counts them.
    for (const LayerRun& r : layer.runs()) {
        if (r.value >= 16) {
            out.nonZero += r.length;
        }
    }
    Pw0Encoder enc(out.data);
    if (portrait) {
        // Rare path: decode, rotate (transpose + flips), encode.
        std::vector<std::uint8_t> src(std::size_t(w) * std::size_t(h));
        layer.decode(src);
        // Output is h wide, w tall; output (x, y) = source (y', x') with flips applied before transposing.
        for (int oy = 0; oy < w; ++oy) {
            for (int ox = 0; ox < h; ++ox) {
                int sx = oy, sy = ox;
                if (flipCols) {
                    sx = w - 1 - sx;
                }
                if (flipRows) {
                    sy = h - 1 - sy;
                }
                enc.feed(src[std::size_t(sy) * std::size_t(w) + std::size_t(sx)] >> 4, 1);
            }
        }
        enc.flush();
        return out;
    }
    // Row starts within the run list.
    struct RowStart
    {
        std::uint32_t run, offset;
    };
    std::vector<RowStart> starts(std::size_t(h) + 1);
    {
        std::uint32_t ri = 0;
        const auto& runs = layer.runs();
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
    const auto& runs = layer.runs();
    std::vector<std::pair<int, std::uint32_t>> rowRuns;
    for (int oy = 0; oy < h; ++oy) {
        const int sy = flipRows ? h - 1 - oy : oy;
        std::uint32_t ri = starts[std::size_t(sy)].run, off = starts[std::size_t(sy)].offset;
        std::uint32_t left = std::uint32_t(w);
        if (!flipCols) {
            while (left > 0 && ri < runs.size()) {
                const std::uint32_t n = std::min(left, runs[ri].length - off);
                enc.feed(runs[ri].value >> 4, n);
                left -= n;
                off = 0;
                ++ri;
            }
            enc.feed(0, left);
            continue;
        }
        rowRuns.clear();
        while (left > 0 && ri < runs.size()) {
            const std::uint32_t n = std::min(left, runs[ri].length - off);
            rowRuns.emplace_back(runs[ri].value >> 4, n);
            left -= n;
            off = 0;
            ++ri;
        }
        enc.feed(0, left);
        for (auto it = rowRuns.rbegin(); it != rowRuns.rend(); ++it) {
            enc.feed(it->first, it->second);
        }
    }
    enc.flush();
    return out;
}

std::uint16_t rgb565(int r, int g, int b)
{
    return std::uint16_t(((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3));
}

} // namespace

const std::vector<Machine>& machines()
{
    // Versions per extension from UVtools' GetAvailableVersionsForExtension (version 1 left out); default versions
    // from the FILEVERSION_ notes of UVtools' PrusaSlicer printer profiles. Machine names as UVtools writes them.
    constexpr std::uint32_t a = kVersion515, b = kVersion516, c = kVersion517, d = kVersion518;
    static const std::vector<Machine> list{
        {"pwmo", "Photon Mono", "Photon Mono", {a, b}, b},
        {"pwms", "Photon Mono SE", "Photon Mono SE", {a, b}, b},
        {"pmsq", "Photon Mono SQ", "Photon Mono SQ", {a, b}, b},
        {"pwma", "Photon Mono 4K", "Photon Mono 4K", {a, b}, b},
        {"pwmx", "Photon Mono X", "Photon Mono X", {a, b}, b},
        {"pmx2", "Photon Mono X2", "Photon Mono X2", {a, b, c}, c},
        {"pwmb", "Photon Mono X 6K / M3 Plus", "Photon Mono X 6K / Photon M3 Plus", {a, b, c}, b},
        {"px6s", "Photon Mono X 6Ks", "Photon Mono X 6Ks", {c}, c},
        {"pm3n", "Photon Mono 2", "Photon Mono 2", {c}, c},
        // UVtools lists no versions for pm4n (all allowed); 517 as the Mono 2 and M5 of the same generation.
        {"pm4n", "Photon Mono 4", "Photon Mono 4", {a, b, c, d}, c},
        {"pm3", "Photon M3", "Photon M3", {a, b}, b},
        {"pm3m", "Photon M3 Max", "Photon M3 Max", {a, b}, b},
        {"pm3r", "Photon M3 Premium", "Photon M3 Premium", {a, b, c}, c},
        {"pm5", "Photon Mono M5", "Photon Mono M5", {c}, c},
        {"pm5s", "Photon Mono M5s", "Photon Mono M5s", {d}, d},
        {"m5sp", "Photon Mono M5s Pro", "Photon Mono M5s Pro", {d}, d},
        {"dlp", "Photon Ultra", "Photon Ultra", {a, b}, b},
        {"dl2p", "Photon D2", "Photon D2", {a, b, c}, c},
    };
    return list;
}

const Machine* machineFor(std::string_view extension)
{
    for (const Machine& m : machines()) {
        if (m.extension == extension) {
            return &m;
        }
    }
    return nullptr;
}

Rgb565Image makePreview(const SliceResult& result, int width, int height)
{
    Rgb565Image img;
    img.width = width;
    img.height = height;
    std::vector<float> top(std::size_t(width) * std::size_t(height), -1.0f);
    // Fit the screen into the preview keeping the aspect ratio.
    const double screenW = result.width * result.pixelWidthMm, screenH = result.height * result.pixelDepthMm;
    const double scale = std::min(width / screenW, height / screenH); // preview px per mm
    const double offX = (width - screenW * scale) / 2, offY = (height - screenH * scale) / 2;
    const std::size_t n = result.layers.size();
    for (std::size_t li = 0; li < n; ++li) {
        const LayerImage& layer = result.layers[li];
        if (layer.empty()) {
            continue;
        }
        const float t = n > 1 ? float(li) / float(n - 1) : 1.0f;
        std::uint64_t pos = 0;
        for (const LayerRun& r : layer.runs()) {
            if (r.value >= 128) {
                std::uint64_t p = pos, end = pos + r.length;
                while (p < end) {
                    const int y = int(p / std::uint64_t(result.width));
                    const int x0 = int(p % std::uint64_t(result.width));
                    const int x1 =
                        int(std::min<std::uint64_t>(end - std::uint64_t(y) * result.width, result.width));
                    const int py = height - 1 - int(offY + (y + 0.5) * result.pixelDepthMm * scale);
                    const int px0 = int(offX + x0 * result.pixelWidthMm * scale);
                    const int px1 = int(offX + x1 * result.pixelWidthMm * scale);
                    if (py >= 0 && py < height) {
                        for (int px = std::max(0, px0); px <= std::min(width - 1, px1); ++px) {
                            float& v = top[std::size_t(py) * std::size_t(width) + std::size_t(px)];
                            v = std::max(v, t);
                        }
                    }
                    p = std::uint64_t(y + 1) * result.width;
                }
            }
            pos += r.length;
        }
    }
    img.pixels.resize(top.size());
    for (std::size_t i = 0; i < top.size(); ++i) {
        const float t = top[i];
        img.pixels[i] =
            t < 0 ? rgb565(24, 26, 30) : rgb565(int(60 + 120 * t), int(140 + 100 * t), int(170 + 80 * t));
    }
    return img;
}

std::vector<std::uint8_t> encodePw0(const std::vector<std::uint8_t>& image)
{
    std::vector<std::uint8_t> out;
    Pw0Encoder enc(out);
    std::size_t i = 0;
    while (i < image.size()) {
        const int c = image[i] >> 4;
        std::size_t j = i + 1;
        while (j < image.size() && (image[j] >> 4) == c) {
            ++j;
        }
        enc.feed(c, std::uint32_t(j - i));
        i = j;
    }
    enc.flush();
    return out;
}

bool decodePw0(const std::uint8_t* data, std::size_t size, std::vector<std::uint8_t>& image)
{
    std::size_t pixel = 0;
    const std::size_t total = image.size();
    for (std::size_t i = 0; i < size; ++i) {
        const int b = data[i];
        const int code = b >> 4;
        std::size_t repeat = std::size_t(b & 0xf);
        std::uint8_t colour;
        if (code == 0 || code == 0xf) {
            colour = code == 0 ? 0 : 255;
            if (++i >= size) {
                repeat = total - pixel;
            } else {
                repeat = (repeat << 8) + data[i];
            }
        } else {
            colour = std::uint8_t((code << 4) | code);
        }
        if (pixel + repeat > total) {
            return false;
        }
        std::memset(image.data() + pixel, colour, repeat);
        pixel += repeat;
        if (pixel == total) {
            break;
        }
    }
    return pixel == total;
}

std::optional<std::string> write(const ExportInput& in, std::vector<std::uint8_t>& out,
                                 SliceProgress* progress, std::stop_token stop)
{
    if (!in.layers || in.layers->layers.empty()) {
        return "nothing to export";
    }
    const Machine* machine = machineFor(in.printer.outputFormat);
    if (!machine) {
        return "unsupported output format: " + in.printer.outputFormat;
    }
    if (std::find(machine->versions.begin(), machine->versions.end(), in.version) ==
        machine->versions.end()) {
        return "unsupported file version " + std::to_string(in.version) + " for ." + std::string(machine->extension);
    }
    const SliceResult& sr = *in.layers;
    const bool portrait = in.printer.orientation == ImageOrientation::Portrait;
    const int outW = portrait ? sr.height : sr.width;
    const int outH = portrait ? sr.width : sr.height;
    const ResinProfile& resin = in.resin;
    const std::size_t layerCount = sr.layers.size();
    const bool v516 = in.version >= kVersion516;
    const bool v517 = in.version >= kVersion517;
    const bool v518 = in.version >= kVersion518;

    // 1. Encode layers in parallel. File image row 0 = max Y (flip rows) unless the printer mirrors Y.
    const bool flipRows = !in.printer.mirrorY;
    const bool flipCols = in.printer.mirrorX;
    std::vector<EncodedLayer> encoded(layerCount);
    if (progress) {
        progress->layersTotal = int(layerCount);
        progress->layersDone = 0;
    }
    {
        std::atomic<std::size_t> next{0};
        std::atomic<bool> stopped{false};
        const unsigned threads = std::max(1u, std::thread::hardware_concurrency());
        std::vector<std::jthread> pool;
        for (unsigned t = 0; t < threads; ++t) {
            pool.emplace_back([&] {
                for (;;) {
                    const std::size_t i = next.fetch_add(1);
                    if (i >= layerCount || stopped) {
                        return;
                    }
                    if (stop.stop_requested()) {
                        stopped = true;
                        return;
                    }
                    encoded[i] = encodeLayer(sr.layers[i], flipRows, flipCols, portrait);
                    if (progress) {
                        progress->layersDone.fetch_add(1, std::memory_order_relaxed);
                    }
                }
            });
        }
    }
    if (stop.stop_requested()) {
        return "cancelled";
    }
    const Rgb565Image preview = in.preview.pixels.empty() ? makePreview(sr, 224, 168) : in.preview;
    const Rgb565Image preview2 =
        !v518 ? Rgb565Image{} : (in.preview2.pixels.empty() ? makePreview(sr, 330, 190) : in.preview2);

    // 2. Tables. Counts and lengths per version as UVtools' EncodeInternally.
    out.clear();
    std::size_t dataSize = 0;
    for (const auto& e : encoded) {
        dataSize += e.data.size();
    }
    out.reserve(200000 + layerCount * 80 + dataSize);
    Writer w(out);
    // File mark (addresses patched at the end).
    w.str("ANYCUBIC", kMarkSize);
    w.u32(in.version);
    w.u32(v518 ? 11 : v517 ? 9 : v516 ? 8 : 5); // number of tables
    const std::size_t aHeader = w.pos();
    w.u32(0);
    const std::size_t aSoftware = w.pos();
    w.u32(0);
    const std::size_t aPreview = w.pos();
    w.u32(0);
    const std::size_t aColour = w.pos();
    w.u32(0);
    const std::size_t aLayerDef = w.pos();
    w.u32(0);
    const std::size_t aExtra = w.pos();
    w.u32(0);
    std::size_t aMachine = 0;
    if (v516) {
        aMachine = w.pos();
        w.u32(0);
    }
    const std::size_t aLayerImage = w.pos();
    w.u32(0);
    std::size_t aModel = 0, aSubLayers = 0, aPreview2 = 0;
    if (v517) {
        aModel = w.pos();
        w.u32(0);
    }
    if (v518) {
        aSubLayers = w.pos();
        w.u32(0);
        aPreview2 = w.pos();
        w.u32(0);
    }

    // Header (table length without the base).
    w.patchU32(aHeader, std::uint32_t(w.pos()));
    w.str("HEADER", kMarkSize);
    w.u32(v518 ? 96 : v517 ? 92 : v516 ? 84 : 80);
    // Pixel sizes rounded to 0.001 µm as UVtools writes them.
    auto um = [](double mm) { return std::round(mm * 1000.0 * 1000.0) / 1000.0; };
    const double pixelUm = um(std::max(sr.pixelWidthMm, sr.pixelDepthMm));
    w.f32(pixelUm);
    w.f32(sr.layerHeightMm);
    w.f32(resin.normalExposureS);
    w.f32(resin.normalLightOffS); // one light-off delay ("wait time before cure") for all layers
    w.f32(resin.bottomExposureS);
    w.f32(resin.bottomLayers);
    // Two-stage lifts (UVtools): header and layer definitions carry the total height at the first-stage speed.
    const double bottomLift2 = std::max(0.0, resin.bottomLift2HeightMm);
    const double normalLift2 = std::max(0.0, resin.normalLift2HeightMm);
    const bool twoStage = v516 && (bottomLift2 > 0 || normalLift2 > 0);
    w.f32(resin.normalLiftHeightMm + normalLift2);
    w.f32(resin.normalLiftSpeedMmS);
    w.f32(resin.retractSpeedMmS);
    w.f32(in.stats.volumeMl);
    w.u32(std::uint32_t(std::clamp(resin.antiAliasing, 1, 16)));
    w.u32(std::uint32_t(outW));
    w.u32(std::uint32_t(outH));
    w.f32(0); // weight (g): no resin density yet
    w.f32(0); // price
    w.str("$", 4);
    w.u32(resin.transitionLayers > 0 ? 1 : 0); // per-layer settings (transition exposures differ)
    w.u32(std::uint32_t(std::lround(in.stats.printSeconds)));
    w.u32(std::uint32_t(resin.transitionLayers));
    w.u32(0); // transition layer type
    if (v516) {
        w.u32(twoStage ? 1 : 0); // advanced mode (two-stage lifts, "TSMC")
    }
    if (v517) {
        w.u16(0); // grey
        w.u16(0); // blur level
        w.u32(0); // resin type
    }
    if (v518) {
        w.u32(0); // intelligent mode (printer sets the exposure): off
    }

    // Preview (RGB565, little-endian). Table length includes the base and the data.
    w.patchU32(aPreview, std::uint32_t(w.pos()));
    const std::uint32_t pvBytes = std::uint32_t(preview.width) * std::uint32_t(preview.height) * 2;
    w.str("PREVIEW", kMarkSize);
    w.u32(std::uint32_t(kTableBase + 12) + pvBytes);
    w.u32(std::uint32_t(preview.width));
    w.str("x", 4);
    w.u32(std::uint32_t(preview.height));
    for (std::size_t i = 0; i < std::size_t(preview.width) * std::size_t(preview.height); ++i) {
        w.u16(i < preview.pixels.size() ? preview.pixels[i] : 0);
    }

    // Layer image colour table (grey value of each 4-bit level).
    w.patchU32(aColour, std::uint32_t(w.pos()));
    const int aa = std::clamp(resin.antiAliasing, 1, 16);
    w.u32(0);  // use full greyscale
    w.u32(16); // grey max count
    const double increment = 255.0 / aa;
    for (int i = 0; i < 16; ++i) {
        const std::uint8_t g = std::uint8_t(std::min((i + 1) * increment, 255.0));
        w.bytes(&g, 1);
    }
    w.u32(0); // unknown

    // Layer definitions (patched once the data addresses are known).
    const std::size_t layerDefAt = w.pos();
    w.patchU32(aLayerDef, std::uint32_t(layerDefAt));
    w.str("LAYERDEF", kMarkSize);
    w.u32(std::uint32_t(4 + 32 * layerCount));
    w.u32(std::uint32_t(layerCount));
    const std::size_t defsAt = w.pos();
    w.zeros(32 * layerCount);
    const std::size_t afterDefs = w.pos();
    w.patchU32(aExtra, std::uint32_t(afterDefs)); // version 515: points at the layer data (as UVtools)

    std::size_t subDefsAt = 0;
    if (v516) {
        // Extra: per-group two-stage lifts. Per stage: height, lift speed, retract speed of that stretch; stage 1
        // (nearest the vat) is retracted last, slowly ("retract speed 2"), stage 2 first, fast ("retract speed 1").
        // No retract distances: the platform comes back the way it went up (the printer profile says so).
        w.str("EXTRA", kMarkSize);
        w.u32(24); // UVtools: "Don't know why..."
        w.u32(2);
        w.f32(resin.bottomLiftHeightMm);
        w.f32(resin.bottomLiftSpeedMmS);
        w.f32(resin.bottomRetract2SpeedMmS); // bottom retract speed 2 (slow)
        w.f32(bottomLift2);
        w.f32(bottomLift2 > 0 ? resin.bottomLift2SpeedMmS : resin.bottomLiftSpeedMmS);
        w.f32(resin.bottomRetractSpeedMmS); // bottom retract speed 1 (fast)
        w.u32(2);
        w.f32(resin.normalLiftHeightMm);
        w.f32(resin.normalLiftSpeedMmS);
        w.f32(resin.retract2SpeedMmS); // retract speed 2 (slow)
        w.f32(normalLift2);
        w.f32(normalLift2 > 0 ? resin.normalLift2SpeedMmS : resin.normalLiftSpeedMmS);
        w.f32(resin.retractSpeedMmS); // retract speed 1 (fast)

        // Machine (table length includes the base): 156 bytes, 224 from version 518.
        w.patchU32(aMachine, std::uint32_t(w.pos()));
        w.str("MACHINE", kMarkSize);
        w.u32(v518 ? 224 : 156);
        w.str(machine->name, 96);
        w.str("pw0Img", 16);
        w.u32(16);                          // max anti-aliasing level
        w.u32(v518 ? 15 : v517 ? 7 : 1);    // property fields
        w.f32(in.printer.screenWidthMm);
        w.f32(in.printer.screenDepthMm);
        w.f32(in.printer.buildHeightMm);
        w.u32(machine->versions.back());    // max file version
        w.u32(6506241);                     // machine background
        if (v518) {
            w.f32(um(sr.pixelWidthMm));
            w.f32(um(sr.pixelDepthMm));
            w.zeros(8 * 4); // padding 1–8
            w.u32(1);       // display count
            w.u32(0);       // padding 9
            w.u16(std::uint16_t(outW));
            w.u16(std::uint16_t(outH));
            w.zeros(4 * 4); // padding 10–13
        }

        if (v517) {
            // Software (its own layout: 32-byte name, table length 164 including everything).
            w.patchU32(aSoftware, std::uint32_t(w.pos()));
            w.str("ResinForge", 32);
            w.u32(164);
            w.str(in.softwareVersion, 32);
#if defined(_WIN32)
            w.str("win-x64", 64);
#elif defined(__APPLE__)
            w.str("osx", 64);
#else
            w.str("linux-x64", 64);
#endif
            w.str("3.3-CoreProfile", 32);

            // Model: lit-area bounds in millimeters in the file image (row 0 = top), centered on the plate.
            int minC = outW, minR = outH, maxC = -1, maxR = -1;
            for (const LayerImage& layer : sr.layers) {
                std::uint64_t pos = 0;
                for (const LayerRun& r : layer.runs()) {
                    if (r.value >= 16) { // lit in the file image (16 levels)
                        const std::uint64_t first = pos, last = pos + r.length - 1;
                        const int y0 = int(first / std::uint64_t(sr.width)), y1 = int(last / std::uint64_t(sr.width));
                        const int x0 = y0 == y1 ? int(first % std::uint64_t(sr.width)) : 0;
                        const int x1 = y0 == y1 ? int(last % std::uint64_t(sr.width)) : sr.width - 1;
                        // Source (x, y) → file (column, row) with the export flips (portrait: transposed).
                        for (const int sy : {y0, y1}) {
                            for (const int sx : {x0, x1}) {
                                const int fx = flipCols ? sr.width - 1 - sx : sx;
                                const int fy = flipRows ? sr.height - 1 - sy : sy;
                                const int col = portrait ? fy : fx, row = portrait ? fx : fy;
                                minC = std::min(minC, col);
                                maxC = std::max(maxC, col);
                                minR = std::min(minR, row);
                                maxR = std::max(maxR, row);
                            }
                        }
                    }
                    pos += r.length;
                }
            }
            const double pw = (portrait ? sr.pixelDepthMm : sr.pixelWidthMm);
            const double ph = (portrait ? sr.pixelWidthMm : sr.pixelDepthMm);
            const double halfW = outW * pw / 2, halfH = outH * ph / 2;
            auto r4 = [](double v) { return std::round(v * 10000.0) / 10000.0; }; // as UVtools (0.0001 mm)
            w.patchU32(aModel, std::uint32_t(w.pos()));
            w.str("MODEL", kMarkSize);
            w.u32(std::uint32_t(kTableBase + 32));
            if (maxC < 0) {
                w.zeros(24);
            } else {
                w.f32(r4(minC * pw - halfW));
                w.f32(r4(minR * ph - halfH));
                w.f32(0);
                w.f32(r4((maxC + 1) * pw - halfW));
                w.f32(r4((maxR + 1) * ph - halfH));
                w.f32(double(layerCount) * sr.layerHeightMm);
            }
            w.u32(0); // supports enabled: no
            w.f32(0); // supports density
        }
        if (v518) {
            // Sub-layer definitions (filled with the layer definitions), then the second preview.
            w.patchU32(aSubLayers, std::uint32_t(w.pos()));
            w.str("SUBIMGS", kMarkSize);
            w.u32(std::uint32_t(kTableBase + 8 + 44 * layerCount));
            w.u32(std::uint32_t(layerCount));
            w.u32(1); // index
            subDefsAt = w.pos();
            w.zeros(44 * layerCount);
            const std::uint32_t p2Bytes = std::uint32_t(preview2.width) * std::uint32_t(preview2.height) * 2;
            w.patchU32(aPreview2, std::uint32_t(w.pos()));
            w.str("PREVIEW2", kMarkSize);
            w.u32(std::uint32_t(kTableBase + 12) + p2Bytes);
            w.u32(std::uint32_t(preview2.width));
            w.u16(4293); // background colour 1 (UVtools)
            w.u16(0);    // background colour 2
            w.u32(std::uint32_t(preview2.height));
            for (std::size_t i = 0; i < std::size_t(preview2.width) * std::size_t(preview2.height); ++i) {
                w.u16(i < preview2.pixels.size() ? preview2.pixels[i] : 0);
            }
        }
    }

    // Layer data.
    w.patchU32(aLayerImage, std::uint32_t(w.pos()));
    for (std::size_t i = 0; i < layerCount; ++i) {
        const bool bottom = int(i) < resin.bottomLayers;
        const std::size_t at = w.pos();
        w.bytes(encoded[i].data.data(), encoded[i].data.size());
        // Definition entry (written into the reserved LAYERDEF slot).
        std::vector<std::uint8_t> entry;
        Writer e(entry);
        e.u32(std::uint32_t(at));
        e.u32(std::uint32_t(encoded[i].data.size()));
        e.f32(bottom ? resin.bottomLiftHeightMm + bottomLift2 : resin.normalLiftHeightMm + normalLift2);
        e.f32(bottom ? resin.bottomLiftSpeedMmS : resin.normalLiftSpeedMmS);
        e.f32(layerExposure(resin, int(i)));
        e.f32(sr.layerHeightMm);
        e.u32(encoded[i].nonZero);
        e.u32(0);
        std::memcpy(out.data() + defsAt + 32 * i, entry.data(), 32);
        if (v518) {
            // Sub-layer entry: address, length, non-zero pixels, 8 zero floats.
            std::memcpy(out.data() + subDefsAt + 44 * i, entry.data(), 8);
            std::memcpy(out.data() + subDefsAt + 44 * i + 8, entry.data() + 24, 4);
        }
    }
    if (out.size() > std::numeric_limits<std::uint32_t>::max()) {
        return "file larger than 4 GB";
    }
    return std::nullopt;
}

std::optional<File> read(const std::vector<std::uint8_t>& data, std::string* error)
{
    auto fail = [&](const char* why) -> std::optional<File> {
        if (error) {
            *error = why;
        }
        return std::nullopt;
    };
    Reader r(data, 0);
    if (r.str(kMarkSize) != "ANYCUBIC") {
        return fail("not an Anycubic file");
    }
    File f;
    f.version = r.u32();
    if (f.version < kVersion515 || f.version > kVersion518) {
        return fail("unsupported version");
    }
    f.tables = r.u32();
    const std::uint32_t header = r.u32();
    const std::uint32_t software = r.u32();
    const std::uint32_t preview = r.u32();
    const std::uint32_t colour = r.u32();
    const std::uint32_t layerDef = r.u32();
    r.u32(); // extra
    const std::uint32_t machine = f.version >= kVersion516 ? r.u32() : 0;
    r.u32(); // layer image
    const std::uint32_t model = f.version >= kVersion517 ? r.u32() : 0;
    const std::uint32_t subLayers = f.version >= kVersion518 ? r.u32() : 0;
    const std::uint32_t preview2 = f.version >= kVersion518 ? r.u32() : 0;
    if (!r.ok()) {
        return fail("truncated file mark");
    }
    {
        Reader h(data, header);
        if (h.str(kMarkSize) != "HEADER") {
            return fail("HEADER expected");
        }
        f.headerLength = h.u32();
        f.pixelSizeUm = h.f32();
        f.layerHeight = h.f32();
        f.exposure = h.f32();
        f.lightOff = h.f32();
        f.bottomExposure = h.f32();
        f.bottomLayers = h.f32();
        f.liftHeight = h.f32();
        f.liftSpeed = h.f32();
        f.retractSpeed = h.f32();
        f.volumeMl = h.f32();
        f.antiAliasing = h.u32();
        f.resolutionX = h.u32();
        f.resolutionY = h.u32();
        h.f32();
        h.f32();
        h.skip(4);
        f.perLayerSettings = h.u32() != 0;
        f.printTime = h.u32();
        f.transitionLayers = h.u32();
        if (f.version >= kVersion516) {
            h.u32(); // transition layer type
            f.advancedMode = h.u32() != 0;
        }
        if (!h.ok()) {
            return fail("truncated header");
        }
    }
    if (preview) {
        Reader p(data, preview);
        if (p.str(kMarkSize) != "PREVIEW") {
            return fail("PREVIEW expected");
        }
        p.u32();
        f.previewWidth = int(p.u32());
        p.skip(4);
        f.previewHeight = int(p.u32());
    }
    if (colour) {
        Reader c(data, colour);
        c.u32();
        const std::uint32_t n = c.u32();
        for (std::uint32_t i = 0; i < n && i < 256 && colour + 8 + i < data.size(); ++i) {
            f.greyTable.push_back(data[colour + 8 + i]);
        }
    }
    {
        Reader l(data, layerDef);
        if (l.str(kMarkSize) != "LAYERDEF") {
            return fail("LAYERDEF expected");
        }
        l.u32();
        const std::uint32_t n = l.u32();
        if (std::uint64_t(n) * 32 > data.size()) {
            return fail("bad layer count");
        }
        f.layers.resize(n);
        for (auto& d : f.layers) {
            d.address = l.u32();
            d.length = l.u32();
            d.liftHeight = l.f32();
            d.liftSpeed = l.f32();
            d.exposure = l.f32();
            d.layerHeight = l.f32();
            d.nonZeroPixels = l.u32();
            l.u32();
        }
        if (!l.ok()) {
            return fail("truncated layer definitions");
        }
        if (f.version >= kVersion516) {
            Reader e(data, l.pos());
            if (e.str(kMarkSize) != "EXTRA") {
                return fail("EXTRA expected");
            }
            e.u32();
            e.u32();
            f.bottomLiftHeight = e.f32();
            f.bottomLiftSpeed = e.f32();
            f.bottomRetract2Speed = e.f32();
            f.bottomLift2Height = e.f32();
            f.bottomLift2Speed = e.f32();
            f.bottomRetractSpeed = e.f32();
            e.u32();
            f.normalLiftHeight = e.f32();
            f.normalLiftSpeed = e.f32();
            f.normalRetract2Speed = e.f32();
            f.normalLift2Height = e.f32();
            f.normalLift2Speed = e.f32();
            f.normalRetractSpeed = e.f32();
            if (!e.ok()) {
                return fail("truncated EXTRA");
            }
        }
    }
    if (machine) {
        Reader m(data, machine);
        if (m.str(kMarkSize) != "MACHINE") {
            return fail("MACHINE expected");
        }
        f.machineTableLength = m.u32();
        f.machineName = m.str(96);
        f.layerImageFormat = m.str(16);
        m.u32();
        f.propertyFields = m.u32();
        f.displayWidth = m.f32();
        f.displayHeight = m.f32();
        f.machineZ = m.f32();
        f.maxFileVersion = m.u32();
        m.u32(); // background
        if (f.machineTableLength >= 224) {
            f.pixelWidthUm = m.f32();
            f.pixelHeightUm = m.f32();
            m.skip(32);
            f.displayCount = m.u32();
            m.u32();
            f.machineResolutionX = m.u16();
            f.machineResolutionY = m.u16();
        }
        if (!m.ok()) {
            return fail("truncated MACHINE");
        }
    }
    if (software) {
        Reader sw(data, software);
        f.softwareName = sw.str(32);
        sw.u32();
        f.softwareVersion = sw.str(32);
        if (!sw.ok()) {
            return fail("truncated software table");
        }
    }
    if (model) {
        Reader m(data, model);
        if (m.str(kMarkSize) != "MODEL") {
            return fail("MODEL expected");
        }
        m.u32();
        f.modelMinX = m.f32();
        f.modelMinY = m.f32();
        f.modelMinZ = m.f32();
        f.modelMaxX = m.f32();
        f.modelMaxY = m.f32();
        f.modelMaxZ = m.f32();
        f.hasModel = m.ok();
    }
    if (subLayers) {
        Reader sl(data, subLayers);
        if (sl.str(kMarkSize) != "SUBIMGS") {
            return fail("SUBIMGS expected");
        }
        sl.u32();
        const std::uint32_t n = sl.u32();
        sl.u32(); // index
        if (std::uint64_t(n) * 44 > data.size()) {
            return fail("bad sub-layer count");
        }
        f.subLayers.resize(n);
        for (auto& d : f.subLayers) {
            d.address = sl.u32();
            d.length = sl.u32();
            d.nonZeroPixels = sl.u32();
            sl.skip(32);
        }
        if (!sl.ok()) {
            return fail("truncated sub-layer definitions");
        }
    }
    if (preview2) {
        Reader p(data, preview2);
        if (p.str(kMarkSize) != "PREVIEW2") {
            return fail("PREVIEW2 expected");
        }
        p.u32();
        f.preview2Width = int(p.u32());
        p.skip(4);
        f.preview2Height = int(p.u32());
    }
    for (const auto& d : f.layers) {
        if (std::uint64_t(d.address) + d.length > data.size()) {
            return fail("layer data outside the file");
        }
    }
    return f;
}

std::optional<std::vector<std::uint8_t>> decodeLayer(const File& file, const std::vector<std::uint8_t>& data,
                                                     std::size_t layer)
{
    if (layer >= file.layers.size()) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> image(std::size_t(file.resolutionX) * std::size_t(file.resolutionY));
    const LayerDef& d = file.layers[layer];
    if (!decodePw0(data.data() + d.address, d.length, image)) {
        return std::nullopt;
    }
    return image;
}

} // namespace resinforge::core::anycubic
