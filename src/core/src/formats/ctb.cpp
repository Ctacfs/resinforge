// Chitu CTB writer/reader. Ported from UVtools (ChituboxFile.cs, CtbRleCodec.cs; AGPL-3.0-or-later,
// (c) Tiago Conceição): table layout, field order and constants follow that implementation.

#include "resintinker/core/formats/ctb.hpp"

#include "exportwalk.hpp"
#include "resintinker/core/formats/anycubic.hpp" // makePreview

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <string_view>
#include <thread>

namespace resintinker::core::ctb {
namespace {

static_assert(std::numeric_limits<float>::is_iec559, "IEEE-754 floats required");

constexpr std::size_t kHeaderSize = 112;
constexpr std::size_t kPreviewHeaderSize = 32;
constexpr std::size_t kPrintParametersSize = 60;
constexpr std::size_t kSlicerInfoSize = 76; // without the machine name
constexpr std::size_t kLayerDefSize = 36;
constexpr std::size_t kLayerDefExSize = kLayerDefSize + 48;
constexpr std::size_t kPrintParametersV4Size = 84 + 380; // fields + reserved block
constexpr std::uint32_t kMaxRunLength = 0xfffffff;
constexpr std::uint16_t kPreviewRepeat = 0x20;
constexpr std::uint32_t kPreviewRunLimit = 0xfff;

// The disclaimer ChiTuBox 1.9 writes into version 4 files (320 bytes), copied as UVtools writes it.
constexpr std::string_view kV4Disclaimer =
    "Layout and record format for the ctb and cbddlp file types are the copyrighted programs or codes of CBD "
    "Technology (China) Inc..The Customer or User shall not in any manner reproduce, distribute, modify, decompile, "
    "disassemble, decrypt, extract, reverse engineer, lease, assign, or sublicense the said programs or codes.";

constexpr double kMinutes = 60.0; // CTB speeds are mm/min, ResinTinker's mm/s

class Writer
{
public:
    explicit Writer(std::vector<std::uint8_t>& out) : m_out(out) {}
    std::size_t pos() const { return m_out.size(); }
    void u8(std::uint8_t v) { m_out.push_back(v); }
    void u16(std::uint16_t v)
    {
        m_out.push_back(std::uint8_t(v));
        m_out.push_back(std::uint8_t(v >> 8));
    }
    void u32(std::uint32_t v)
    {
        for (int i = 0; i < 4; ++i) {
            m_out.push_back(std::uint8_t(v >> (8 * i)));
        }
    }
    void f32(double v) { u32(std::bit_cast<std::uint32_t>(float(v))); }
    void bytes(const void* p, std::size_t n)
    {
        const auto* b = static_cast<const std::uint8_t*>(p);
        m_out.insert(m_out.end(), b, b + n);
    }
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
    Reader(const std::vector<std::uint8_t>& data, std::size_t at) : m_data(data), m_pos(at) {}
    bool ok() const { return m_ok; }
    std::size_t pos() const { return m_pos; }
    std::uint8_t u8()
    {
        if (!need(1)) {
            return 0;
        }
        return m_data[m_pos++];
    }
    std::uint16_t u16()
    {
        if (!need(2)) {
            return 0;
        }
        const auto v = std::uint16_t(m_data[m_pos] | (m_data[m_pos + 1] << 8));
        m_pos += 2;
        return v;
    }
    std::uint32_t u32()
    {
        if (!need(4)) {
            return 0;
        }
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            v |= std::uint32_t(m_data[m_pos + std::size_t(i)]) << (8 * i);
        }
        m_pos += 4;
        return v;
    }
    float f32() { return std::bit_cast<float>(u32()); }
    std::string str(std::size_t n)
    {
        if (!need(n)) {
            return {};
        }
        std::string s(reinterpret_cast<const char*>(m_data.data() + m_pos), n);
        m_pos += n;
        while (!s.empty() && s.back() == '\0') {
            s.pop_back();
        }
        return s;
    }

private:
    bool need(std::size_t n)
    {
        if (!m_ok || m_pos + n > m_data.size()) {
            m_ok = false;
            return false;
        }
        return true;
    }
    const std::vector<std::uint8_t>& m_data;
    std::size_t m_pos;
    bool m_ok = true;
};

// CtbRleCodec.Encode/AddRep: a byte with the 7-bit grey, high bit set when a 1–4 byte run length follows.
class RleEncoder
{
public:
    explicit RleEncoder(std::vector<std::uint8_t>& out) : m_out(out) {}
    void feed(std::uint8_t value, std::uint32_t count)
    {
        const auto grey = std::uint8_t(value >> 1);
        if (grey == m_colour) {
            m_stride += count;
            return;
        }
        addRep(m_stride, m_colour);
        m_colour = grey;
        m_stride = count;
    }
    void flush()
    {
        addRep(m_stride, m_colour);
        m_stride = 0;
    }

private:
    void addRep(std::uint32_t stride, std::uint8_t colour)
    {
        while (stride > kMaxRunLength) {
            addRep(kMaxRunLength, colour);
            stride -= kMaxRunLength;
        }
        if (stride == 0) {
            return;
        }
        if (stride == 1) {
            m_out.push_back(colour);
            return;
        }
        m_out.push_back(std::uint8_t(colour | 0x80));
        if (stride <= 0x7f) {
            m_out.push_back(std::uint8_t(stride));
        } else if (stride <= 0x3fff) {
            m_out.push_back(std::uint8_t((stride >> 8) | 0x80));
            m_out.push_back(std::uint8_t(stride));
        } else if (stride <= 0x1fffff) {
            m_out.push_back(std::uint8_t((stride >> 16) | 0xc0));
            m_out.push_back(std::uint8_t(stride >> 8));
            m_out.push_back(std::uint8_t(stride));
        } else {
            m_out.push_back(std::uint8_t((stride >> 24) | 0xe0));
            m_out.push_back(std::uint8_t(stride >> 16));
            m_out.push_back(std::uint8_t(stride >> 8));
            m_out.push_back(std::uint8_t(stride));
        }
    }

    std::vector<std::uint8_t>& m_out;
    std::uint8_t m_colour = 0x7f;
    std::uint32_t m_stride = 0;
};

// EncodeChituImageRGB15Rle: 16-bit colour words (RGB565 layout, bit 0x20 = repeat flag), a 12-bit repeat count
// (| 0x3000) after flagged words.
std::vector<std::uint8_t> encodePreview(const anycubic::Rgb565Image& img)
{
    std::vector<std::uint8_t> out;
    std::uint16_t colour = 0;
    std::uint32_t rep = 0;
    auto emit = [&](std::uint32_t n, std::uint16_t c) {
        const auto plain = std::uint16_t(c & ~kPreviewRepeat);
        if (n == 0) {
            return;
        }
        if (n <= 2) {
            for (std::uint32_t i = 0; i < n; ++i) {
                out.push_back(std::uint8_t(plain));
                out.push_back(std::uint8_t(plain >> 8));
            }
            return;
        }
        const auto flagged = std::uint16_t(c | kPreviewRepeat);
        const auto count = std::uint16_t((n - 1) | 0x3000);
        out.push_back(std::uint8_t(flagged));
        out.push_back(std::uint8_t(flagged >> 8));
        out.push_back(std::uint8_t(count));
        out.push_back(std::uint8_t(count >> 8));
    };
    for (const std::uint16_t px : img.pixels) {
        const auto c = std::uint16_t(px & ~kPreviewRepeat);
        if (c == colour) {
            if (++rep == kPreviewRunLimit) {
                emit(rep, colour);
                rep = 0;
            }
        } else {
            emit(rep, colour);
            colour = c;
            rep = 1;
        }
    }
    emit(rep, colour);
    return out;
}

Preview decodePreview(const std::vector<std::uint8_t>& data, std::size_t at, std::size_t length, int w, int h)
{
    Preview p;
    p.width = w;
    p.height = h;
    const std::size_t total = std::size_t(w) * std::size_t(h);
    p.pixels.reserve(total);
    const std::size_t end = std::min(data.size(), at + length);
    for (std::size_t i = at; i + 1 < end && p.pixels.size() < total;) {
        const auto dot = std::uint16_t(data[i] | (data[i + 1] << 8));
        i += 2;
        std::size_t repeat = 1;
        if ((dot & kPreviewRepeat) && i + 1 < end) {
            repeat += std::size_t(data[i]) | (std::size_t(data[i + 1] & 0x0f) << 8);
            i += 2;
        }
        const auto c = std::uint16_t(dot & ~kPreviewRepeat);
        for (std::size_t n = 0; n < repeat && p.pixels.size() < total; ++n) {
            p.pixels.push_back(c);
        }
    }
    p.pixels.resize(total, 0);
    return p;
}

std::string machineName(const PrinterProfile& p)
{
    if (!p.model.empty()) {
        return p.vendor.empty() ? p.model : p.vendor + " " + p.model;
    }
    return p.name.empty() ? std::string("ResinTinker") : p.name;
}

} // namespace

const std::vector<std::uint32_t>& versions()
{
    static const std::vector<std::uint32_t> v{2, 3, 4};
    return v;
}

std::map<std::string, std::string> unsupportedFor(std::uint32_t version)
{
    if (version >= 4) {
        return {};
    }
    // Versions 2–3 store one lift and one retract per layer group, one retract speed and no transition layers.
    return {{"bottomLift2HeightMm", "=0"},
            {"normalLift2HeightMm", "=0"},
            {"bottomLift2SpeedMmS", "bottomLiftSpeedMmS"},
            {"normalLift2SpeedMmS", "normalLiftSpeedMmS"},
            {"bottomRetract2HeightMm", "=0"},
            {"normalRetract2HeightMm", "=0"},
            {"bottomRetractSpeedMmS", "retractSpeedMmS"},
            {"bottomRetract2SpeedMmS", "retractSpeedMmS"},
            {"retract2SpeedMmS", "retractSpeedMmS"},
            {"transitionLayers", "=0"}};
}

void cryptLayer(std::uint32_t seed, std::uint32_t layerIndex, std::span<std::uint8_t> data)
{
    if (seed == 0) {
        return;
    }
    const std::uint32_t init = seed * 0x2d83cdacu + 0xd8a83423u;
    std::uint32_t key = (layerIndex * 0x1e1530cdu + 0xec3d47cdu) * init;
    std::size_t i = 0;
    for (; i + 4 <= data.size(); i += 4) {
        std::uint32_t word = 0;
        for (int b = 0; b < 4; ++b) {
            word |= std::uint32_t(data[i + std::size_t(b)]) << (8 * b);
        }
        word ^= key;
        for (int b = 0; b < 4; ++b) {
            data[i + std::size_t(b)] = std::uint8_t(word >> (8 * b));
        }
        key += init;
    }
    for (int shift = 0; i < data.size(); ++i, shift += 8) {
        data[i] = std::uint8_t(data[i] ^ std::uint8_t(key >> shift));
    }
}

std::vector<std::uint8_t> encodeRle(const std::vector<std::uint8_t>& image)
{
    std::vector<std::uint8_t> out;
    RleEncoder enc(out);
    for (std::size_t i = 0; i < image.size();) {
        std::size_t j = i + 1;
        while (j < image.size() && (image[j] >> 1) == (image[i] >> 1)) {
            ++j;
        }
        enc.feed(image[i], std::uint32_t(j - i));
        i = j;
    }
    enc.flush();
    return out;
}

bool decodeRle(const std::uint8_t* data, std::size_t size, std::vector<std::uint8_t>& image)
{
    std::fill(image.begin(), image.end(), std::uint8_t{0});
    std::size_t pixel = 0;
    for (std::size_t n = 0; n < size; ++n) {
        std::uint8_t code = data[n];
        std::size_t stride = 1;
        if (code & 0x80) {
            code = std::uint8_t(code & 0x7f);
            if (++n >= size) {
                return false;
            }
            const std::uint8_t s = data[n];
            std::size_t extra = 0;
            if ((s & 0x80) == 0) {
                stride = s;
            } else if ((s & 0xc0) == 0x80) {
                extra = 1;
            } else if ((s & 0xe0) == 0xc0) {
                extra = 2;
            } else if ((s & 0xf0) == 0xe0) {
                extra = 3;
            } else {
                return false;
            }
            if (extra > 0) {
                if (n + extra >= size) {
                    return false;
                }
                stride = s & (0x7f >> extra);
                for (std::size_t b = 1; b <= extra; ++b) {
                    stride = (stride << 8) | data[n + b];
                }
                n += extra;
            }
        }
        if (code != 0) {
            if (stride > image.size() - std::min(pixel, image.size())) {
                return false;
            }
            std::fill_n(image.begin() + std::ptrdiff_t(pixel), stride, std::uint8_t((code << 1) | 1));
        }
        pixel += stride;
    }
    return true;
}

std::optional<std::string> write(const ExportInput& in, std::vector<std::uint8_t>& out, SliceProgress* progress,
                                 std::stop_token stop)
{
    if (!in.layers || in.layers->layers.empty()) {
        return "nothing to export";
    }
    const auto& vs = versions();
    if (std::find(vs.begin(), vs.end(), in.version) == vs.end()) {
        return "unsupported file version " + std::to_string(in.version) + " for .ctb";
    }
    const SliceResult& sr = *in.layers;
    const std::uint32_t version = in.version;
    const bool v3 = version >= 3, v4 = version >= 4;
    const formats::detail::ExportTransform transform = formats::detail::exportTransform(in.printer);
    const int outW = transform.portrait ? sr.height : sr.width;
    const int outH = transform.portrait ? sr.width : sr.height;
    // Only what this version can store (no second stage, one retract speed, no transition layers below v4).
    PrinterProfile limits;
    limits.unsupportedResinFields = unsupportedFor(version);
    const ResinProfile resin = printerAdjusted(in.resin, limits);
    const std::size_t layerCount = sr.layers.size();

    // 1. Encode layers in parallel.
    std::vector<std::vector<std::uint8_t>> encoded(layerCount);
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
                    RleEncoder enc(encoded[i]);
                    formats::detail::walkLayer(sr.layers[i], transform,
                                      [&](std::uint8_t value, std::uint32_t n) { enc.feed(value, n); });
                    enc.flush();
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

    // 2. Tables, in ChiTuBox's order.
    std::size_t dataSize = 0;
    for (const auto& e : encoded) {
        dataSize += e.size();
    }
    out.clear();
    out.reserve(100000 + layerCount * (kLayerDefSize + kLayerDefExSize) + dataSize);
    Writer w(out);
    w.zeros(kHeaderSize); // patched at the end

    std::uint32_t previewAt[2] = {0, 0};
    const int pvSize[2][2] = {{kLargePreviewWidth, kLargePreviewHeight}, {kSmallPreviewWidth, kSmallPreviewHeight}};
    for (int i = 0; i < 2; ++i) {
        const auto img = anycubic::makePreview(sr, pvSize[i][0], pvSize[i][1]);
        const auto bytes = encodePreview(img);
        previewAt[i] = std::uint32_t(w.pos());
        w.u32(std::uint32_t(img.width));
        w.u32(std::uint32_t(img.height));
        w.u32(std::uint32_t(w.pos() + 4 + 4 + 16)); // image offset: right after this 32-byte record
        w.u32(std::uint32_t(bytes.size()));
        w.zeros(16);
        w.bytes(bytes.data(), bytes.size());
    }

    const double bottomLift2 = v4 ? std::max(0.0, resin.bottomLift2HeightMm) : 0.0;
    const double normalLift2 = v4 ? std::max(0.0, resin.normalLift2HeightMm) : 0.0;
    // Print parameters. Lift heights are the total of both stages (UVtools).
    const auto ppAt = std::uint32_t(w.pos());
    w.f32(resin.bottomLiftHeightMm + bottomLift2);
    w.f32(resin.bottomLiftSpeedMmS * kMinutes);
    w.f32(resin.normalLiftHeightMm + normalLift2);
    w.f32(resin.normalLiftSpeedMmS * kMinutes);
    w.f32(resin.retractSpeedMmS * kMinutes);
    w.f32(in.stats.volumeMl);
    w.f32(0); // weight (g): no resin density yet
    w.f32(0); // cost
    w.f32(resin.bottomLightOffS);
    w.f32(resin.normalLightOffS);
    w.u32(std::uint32_t(std::max(0, resin.bottomLayers)));
    w.zeros(12);
    w.u32(version <= 2 ? 0x1234 : 0); // UVtools writes this marker into version 2 files

    // Slicer info + machine name.
    const auto slicerAt = std::uint32_t(w.pos());
    const std::string name = machineName(in.printer);
    w.f32(bottomLift2);
    w.f32(v4 ? resin.bottomLift2SpeedMmS * kMinutes : 0.0);
    w.f32(normalLift2);
    w.f32(v4 ? resin.normalLift2SpeedMmS * kMinutes : 0.0);
    w.f32(v4 ? std::max(0.0, resin.normalRetract2HeightMm) : 0.0);
    w.f32(v4 ? resin.retract2SpeedMmS * kMinutes : 0.0);
    w.f32(0); // rest time after lift
    w.u32(slicerAt + std::uint32_t(kSlicerInfoSize));
    w.u32(std::uint32_t(name.size()));
    w.u8(v4 ? 0x0f : 0x07); // anti-alias flag: ChiTuBox 1.8.1 writes 7, UVtools (v4) 15
    w.u16(0);
    w.u8(0); // per-layer settings: off, the printer uses the bottom/normal values (as ChiTuBox)
    w.u32(std::uint32_t(std::chrono::duration_cast<std::chrono::minutes>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count()));
    w.u32(std::uint32_t(std::clamp(resin.antiAliasing, 1, 16)));
    w.u32(v4 ? 0x01090000u : 0x01080100u); // ChiTuBox 1.9.0 / 1.8.1
    w.f32(0); // rest time after retract
    w.f32(0); // rest time after lift 2
    w.u32(v4 ? std::uint32_t(std::max(0, resin.transitionLayers)) : 0u);
    const std::size_t v4AddressAt = w.pos();
    w.u32(0); // print parameters v4 address
    w.zeros(8);
    w.bytes(name.data(), name.size());

    if (v4) {
        const auto disclaimerAt = std::uint32_t(w.pos());
        w.bytes(kV4Disclaimer.data(), kV4Disclaimer.size());
        w.patchU32(v4AddressAt, std::uint32_t(w.pos()));
        w.f32(resin.bottomRetractSpeedMmS * kMinutes);
        w.f32(resin.bottomRetract2SpeedMmS * kMinutes);
        w.u32(0);
        w.f32(4); // unknown, 4 in ChiTuBox files
        w.u32(0);
        w.f32(4);
        w.f32(0); // rest time after retract
        w.f32(0); // rest time after lift
        w.f32(0); // rest time before lift
        w.f32(std::max(0.0, resin.bottomRetract2HeightMm));
        w.u32(0);     // unknown
        w.u32(0);     // unknown
        w.u32(5);     // unknown, 5 in ChiTuBox files
        w.u32(std::uint32_t(layerCount - 1)); // last layer index
        w.zeros(16);
        w.u32(disclaimerAt);
        w.u32(std::uint32_t(kV4Disclaimer.size()));
        w.u32(0); // resin parameters address (version 5)
        w.zeros(380);
    }

    // Layer definitions (reserved), then per layer: [extended definition (v3+)] + data.
    const auto defsAt = std::uint32_t(w.pos());
    w.zeros(kLayerDefSize * layerCount);
    for (std::size_t i = 0; i < layerCount; ++i) {
        const bool bottom = int(i) < resin.bottomLayers;
        const auto& data = encoded[i];
        std::vector<std::uint8_t> def;
        Writer d(def);
        d.f32(double(i + 1) * sr.layerHeightMm);
        d.f32(std::nearbyint(layerExposure(resin, int(i)) * 100.0) / 100.0); // 0.01 s, half to even as UVtools
        d.f32(bottom ? resin.bottomLightOffS : resin.normalLightOffS);
        const std::size_t dataAt = w.pos() + (v3 ? kLayerDefExSize : 0);
        d.u32(std::uint32_t(dataAt));
        d.u32(std::uint32_t(data.size()));
        d.u32(0); // page number: files stay below 4 GB
        d.u32(std::uint32_t(v3 ? kLayerDefExSize : kLayerDefSize));
        d.zeros(8);
        std::memcpy(out.data() + defsAt + kLayerDefSize * i, def.data(), kLayerDefSize);
        if (v3) {
            const double lift2 = bottom ? bottomLift2 : normalLift2;
            w.bytes(def.data(), def.size());
            w.u32(std::uint32_t(kLayerDefExSize + data.size()));
            w.f32((bottom ? resin.bottomLiftHeightMm : resin.normalLiftHeightMm) + lift2);
            w.f32((bottom ? resin.bottomLiftSpeedMmS : resin.normalLiftSpeedMmS) * kMinutes);
            w.f32(lift2);
            w.f32(v4 ? (bottom ? resin.bottomLift2SpeedMmS : resin.normalLift2SpeedMmS) * kMinutes : 0.0);
            w.f32((bottom && v4 ? resin.bottomRetractSpeedMmS : resin.retractSpeedMmS) * kMinutes);
            w.f32(v4 ? std::max(0.0, bottom ? resin.bottomRetract2HeightMm : resin.normalRetract2HeightMm) : 0.0);
            w.f32(v4 ? (bottom ? resin.bottomRetract2SpeedMmS : resin.retract2SpeedMmS) * kMinutes : 0.0);
            w.f32(0); // rest before lift
            w.f32(0); // rest after lift
            w.f32(0); // rest after retract
            w.f32(255); // light PWM
        }
        w.bytes(data.data(), data.size());
    }
    if (out.size() > std::numeric_limits<std::uint32_t>::max()) {
        return "file larger than 4 GB";
    }

    // Header.
    std::vector<std::uint8_t> header;
    Writer h(header);
    h.u32(v4 ? kMagicCtbV4 : kMagicCtb);
    h.u32(version);
    h.f32(in.printer.screenWidthMm);
    h.f32(in.printer.screenDepthMm);
    h.f32(in.printer.buildHeightMm);
    h.u32(0);
    h.u32(0);
    h.f32(double(layerCount) * sr.layerHeightMm);
    h.f32(sr.layerHeightMm);
    h.f32(resin.normalExposureS);
    h.f32(resin.bottomExposureS);
    h.f32(resin.normalLightOffS);
    h.u32(std::uint32_t(std::max(0, resin.bottomLayers)));
    h.u32(std::uint32_t(outW));
    h.u32(std::uint32_t(outH));
    h.u32(previewAt[0]);
    h.u32(defsAt);
    h.u32(std::uint32_t(layerCount));
    h.u32(previewAt[1]);
    h.u32(std::uint32_t(std::lround(in.stats.printSeconds)));
    h.u32(in.printer.mirrorX || in.printer.mirrorY ? 1 : 0); // projector type: 1 = LCD (mirrored)
    h.u32(ppAt);
    h.u32(std::uint32_t(kPrintParametersSize));
    h.u32(1); // anti-alias level of the header: always 1 in CTB (grey levels are in the RLE)
    h.u16(255);
    h.u16(255);
    h.u32(0); // encryption key: layer data as is
    h.u32(slicerAt);
    h.u32(std::uint32_t(kSlicerInfoSize));
    std::memcpy(out.data(), header.data(), kHeaderSize);
    return std::nullopt;
}

std::optional<File> read(const std::vector<std::uint8_t>& data, std::string* error)
{
    auto fail = [&](const char* message) -> std::optional<File> {
        if (error) {
            *error = message;
        }
        return std::nullopt;
    };
    File f;
    Reader r(data, 0);
    f.magic = r.u32();
    if (!r.ok() || (f.magic != kMagicCtb && f.magic != kMagicCtbV4)) {
        return fail("not a CTB file");
    }
    f.version = r.u32();
    f.bedX = r.f32();
    f.bedY = r.f32();
    f.bedZ = r.f32();
    r.u32();
    r.u32();
    f.totalHeight = r.f32();
    f.layerHeight = r.f32();
    f.exposure = r.f32();
    f.bottomExposure = r.f32();
    f.lightOff = r.f32();
    f.bottomLayers = r.u32();
    f.resolutionX = r.u32();
    f.resolutionY = r.u32();
    const std::uint32_t largeAt = r.u32();
    const std::uint32_t defsAt = r.u32();
    f.layerCount = r.u32();
    const std::uint32_t smallAt = r.u32();
    f.printTime = r.u32();
    f.projector = r.u32();
    const std::uint32_t ppAt = r.u32();
    r.u32(); // print parameters size
    f.antiAliasLevel = r.u32();
    f.lightPwm = r.u16();
    f.bottomLightPwm = r.u16();
    f.encryptionKey = r.u32();
    const std::uint32_t slicerAt = r.u32();
    const std::uint32_t slicerSize = r.u32();
    if (!r.ok()) {
        return fail("truncated header");
    }
    if (f.version < 2 || f.version > 5) {
        return fail("unsupported CTB version");
    }
    for (int i = 0; i < 2; ++i) {
        const std::uint32_t at = i == 0 ? largeAt : smallAt;
        if (at == 0) {
            continue;
        }
        Reader p(data, at);
        const int pw = int(p.u32()), ph = int(p.u32());
        const std::uint32_t imgAt = p.u32(), imgLen = p.u32();
        if (!p.ok() || pw <= 0 || ph <= 0 || pw > 4096 || ph > 4096) {
            return fail("bad preview");
        }
        (i == 0 ? f.largePreview : f.smallPreview) = decodePreview(data, imgAt, imgLen, pw, ph);
    }
    {
        Reader p(data, ppAt);
        f.bottomLiftHeight = p.f32();
        f.bottomLiftSpeed = p.f32();
        f.liftHeight = p.f32();
        f.liftSpeed = p.f32();
        f.retractSpeed = p.f32();
        f.volumeMl = p.f32();
        f.weightG = p.f32();
        f.cost = p.f32();
        f.bottomLightOff = p.f32();
        f.ppLightOff = p.f32();
        f.ppBottomLayers = p.u32();
        p.u32();
        p.u32();
        p.u32();
        f.ppPadding4 = p.u32();
        if (!p.ok()) {
            return fail("truncated print parameters");
        }
    }
    std::uint32_t v4At = 0;
    if (slicerAt != 0 && slicerSize >= kSlicerInfoSize) {
        Reader s(data, slicerAt);
        f.bottomLift2Height = s.f32();
        f.bottomLift2Speed = s.f32();
        f.lift2Height = s.f32();
        f.lift2Speed = s.f32();
        f.retract2Height = s.f32();
        f.retract2Speed = s.f32();
        s.f32();
        const std::uint32_t nameAt = s.u32(), nameSize = s.u32();
        f.antiAliasFlag = s.u8();
        s.u16();
        f.perLayerSettings = s.u8();
        s.u32();
        f.slicerAntiAliasLevel = s.u32();
        f.softwareVersion = s.u32();
        s.f32();
        s.f32();
        f.transitionLayers = s.u32();
        v4At = s.u32();
        if (!s.ok()) {
            return fail("truncated slicer info");
        }
        Reader n(data, nameAt);
        f.machineName = n.str(nameSize);
    }
    if (f.version >= 4 && v4At != 0) {
        Reader p(data, v4At);
        f.bottomRetractSpeed = p.f32();
        f.bottomRetract2Speed = p.f32();
        for (int i = 0; i < 7; ++i) {
            p.u32();
        }
        f.bottomRetract2Height = p.f32();
        p.u32();
        p.u32();
        p.u32();
        f.lastLayerIndex = p.u32();
        for (int i = 0; i < 4; ++i) {
            p.u32();
        }
        const std::uint32_t disclaimerAt = p.u32(), disclaimerLen = p.u32();
        if (!p.ok()) {
            return fail("truncated print parameters v4");
        }
        f.hasV4 = true;
        Reader d(data, disclaimerAt);
        f.disclaimer = d.str(disclaimerLen);
    }
    f.layers.resize(f.layerCount);
    for (std::uint32_t i = 0; i < f.layerCount; ++i) {
        Reader l(data, std::size_t(defsAt) + kLayerDefSize * i);
        LayerDef& d = f.layers[i];
        d.positionZ = l.f32();
        d.exposure = l.f32();
        d.lightOff = l.f32();
        d.address = l.u32();
        d.size = l.u32();
        d.pageNumber = l.u32();
        d.tableSize = l.u32();
        if (!l.ok() || std::uint64_t(d.address) + d.size > data.size() || d.pageNumber != 0) {
            return fail("bad layer definition");
        }
        if (f.version >= 3 && d.address >= kLayerDefExSize) {
            Reader e(data, d.address - kLayerDefExSize + kLayerDefSize);
            d.extended = true;
            d.totalSize = e.u32();
            d.liftHeight = e.f32();
            d.liftSpeed = e.f32();
            d.lift2Height = e.f32();
            d.lift2Speed = e.f32();
            d.retractSpeed = e.f32();
            d.retract2Height = e.f32();
            d.retract2Speed = e.f32();
            d.restBeforeLift = e.f32();
            d.restAfterLift = e.f32();
            d.restAfterRetract = e.f32();
            d.lightPwm = e.f32();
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
    const LayerDef& d = file.layers[layer];
    std::vector<std::uint8_t> rle(data.begin() + std::ptrdiff_t(d.address),
                                  data.begin() + std::ptrdiff_t(d.address + d.size));
    cryptLayer(file.encryptionKey, std::uint32_t(layer), rle);
    std::vector<std::uint8_t> image(std::size_t(file.resolutionX) * std::size_t(file.resolutionY));
    if (!decodeRle(rle.data(), rle.size(), image)) {
        return std::nullopt;
    }
    return image;
}

} // namespace resintinker::core::ctb
