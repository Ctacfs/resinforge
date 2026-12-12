#include "resintinker/core/stl.hpp"

#include <bit>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace resintinker::core {
namespace {

static_assert(std::endian::native == std::endian::little, "Big-endian hosts are not supported yet");
static_assert(sizeof(float) == 4);

constexpr std::size_t kHeaderSize = 80;
constexpr std::size_t kBinaryPrefix = kHeaderSize + 4;
constexpr std::size_t kTriangleRecord = 50;

bool startsWithSolid(std::span<const char> data)
{
    std::size_t i = 0;
    while (i < data.size() && (data[i] == ' ' || data[i] == '\t' || data[i] == '\r' || data[i] == '\n')) {
        ++i;
    }
    constexpr std::string_view kSolid = "solid";
    return data.size() - i >= kSolid.size() && std::string_view(data.data() + i, kSolid.size()) == kSolid;
}

Result<Mesh> parseBinary(std::span<const char> data, std::uint32_t count)
{
    if (count == 0) {
        return Error{"the file contains no triangles"};
    }
    std::vector<float> positions(static_cast<std::size_t>(count) * 9);
    const char* src = data.data() + kBinaryPrefix;
    float* dst = positions.data();
    for (std::uint32_t t = 0; t < count; ++t) {
        // Skip the 12-byte facet normal; copy 3 vertices (36 bytes).
        std::memcpy(dst, src + 12, 36);
        src += kTriangleRecord;
        dst += 9;
    }
    for (float v : positions) {
        if (!std::isfinite(v)) {
            return Error{"the file contains invalid (NaN or infinite) coordinates"};
        }
    }
    return Mesh{std::move(positions)};
}

class AsciiTokenizer
{
public:
    explicit AsciiTokenizer(std::span<const char> data) : m_data(data) {}

    // Returns the next whitespace-separated token, or an empty view at end of input.
    std::string_view next()
    {
        while (m_pos < m_data.size() && isSpace(m_data[m_pos])) {
            if (m_data[m_pos] == '\n') {
                ++m_line;
            }
            ++m_pos;
        }
        const std::size_t start = m_pos;
        while (m_pos < m_data.size() && !isSpace(m_data[m_pos])) {
            ++m_pos;
        }
        return {m_data.data() + start, m_pos - start};
    }

    // Skips the rest of the current line (used for the free-form "solid <name>" line).
    void skipLine()
    {
        while (m_pos < m_data.size() && m_data[m_pos] != '\n') {
            ++m_pos;
        }
    }

    [[nodiscard]] std::size_t line() const { return m_line; }

private:
    static bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v'; }

    std::span<const char> m_data;
    std::size_t m_pos = 0;
    std::size_t m_line = 1;
};

// Locale-independent float parsing (STL always uses '.' as the decimal separator).
bool parseFloat(std::string_view token, float& out)
{
    if (!token.empty() && token.front() == '+') {
        token.remove_prefix(1);
    }
#ifdef RESINTINKER_HAVE_FLOAT_FROM_CHARS
    const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), out);
    return ec == std::errc{} && ptr == token.data() + token.size() && std::isfinite(out);
#else
    // Fallback (e.g. older Apple libc++): a stream imbued with the classic "C" locale, so the
    // process locale (which Qt sets from the environment) cannot change the decimal separator.
    if (token.empty()) {
        return false;
    }
    std::istringstream in{std::string(token)};
    in.imbue(std::locale::classic());
    in >> out;
    return in && in.peek() == std::char_traits<char>::eof() && std::isfinite(out);
#endif
}

Result<Mesh> parseAscii(std::span<const char> data)
{
    AsciiTokenizer tok(data);
    if (tok.next() != "solid") {
        return Error{"not an STL file"};
    }
    tok.skipLine();

    std::vector<float> positions;
    positions.reserve(data.size() / 25); // rough estimate: ~25 bytes of text per coordinate
    bool sawEnd = false;
    for (std::string_view t = tok.next(); !t.empty(); t = tok.next()) {
        if (t == "vertex") {
            for (int i = 0; i < 3; ++i) {
                float v = 0.0f;
                const std::string_view num = tok.next();
                if (!parseFloat(num, v)) {
                    return Error{"invalid number \"" + std::string(num.substr(0, 32)) + "\" on line " +
                                 std::to_string(tok.line())};
                }
                positions.push_back(v);
            }
        } else if (t == "endsolid") {
            sawEnd = true;
            break;
        }
        // "facet", "normal", "outer", "loop", "endloop", "endfacet" and normal components are ignored.
    }
    if (!sawEnd) {
        return Error{"unexpected end of file (missing \"endsolid\")"};
    }
    if (positions.size() % 9 != 0) {
        return Error{"incomplete triangle (vertex count is not a multiple of 3)"};
    }
    if (positions.empty()) {
        return Error{"the file contains no triangles"};
    }
    return Mesh{std::move(positions)};
}

} // namespace

Result<Mesh> parseStl(std::span<const char> data)
{
    if (data.size() >= kBinaryPrefix) {
        std::uint32_t count = 0;
        std::memcpy(&count, data.data() + kHeaderSize, sizeof(count));
        const std::uint64_t expected = kBinaryPrefix + std::uint64_t{count} * kTriangleRecord;
        if (expected == data.size()) {
            return parseBinary(data, count);
        }
        if (startsWithSolid(data)) {
            return parseAscii(data);
        }
        return Error{"binary STL size mismatch: header declares " + std::to_string(count) + " triangles (" +
                     std::to_string(expected) + " bytes), but the file has " + std::to_string(data.size()) +
                     " bytes; the file may be truncated or not an STL"};
    }
    if (startsWithSolid(data)) {
        return parseAscii(data);
    }
    return Error{"the file is too small to be an STL"};
}

Result<Mesh> readStl(const std::filesystem::path& path)
{
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) {
        return Error{"cannot read the file: " + ec.message()};
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return Error{"cannot open the file"};
    }
    std::vector<char> data(static_cast<std::size_t>(size));
    if (!in.read(data.data(), static_cast<std::streamsize>(data.size()))) {
        return Error{"cannot read the file"};
    }
    return parseStl(data);
}

std::vector<char> writeBinaryStl(const Mesh& mesh)
{
    const auto count = static_cast<std::uint32_t>(mesh.triangleCount());
    std::vector<char> out(kBinaryPrefix + std::size_t{count} * kTriangleRecord, 0);
    constexpr std::string_view kHeader = "binary STL written by ResinTinker";
    std::memcpy(out.data(), kHeader.data(), kHeader.size());
    std::memcpy(out.data() + kHeaderSize, &count, sizeof(count));

    const float* p = mesh.positions().data();
    char* dst = out.data() + kBinaryPrefix;
    for (std::uint32_t t = 0; t < count; ++t, p += 9, dst += kTriangleRecord) {
        const Vec3 a{p[0], p[1], p[2]}, b{p[3], p[4], p[5]}, c{p[6], p[7], p[8]};
        const Vec3 n = normalize(cross(b - a, c - a));
        const float normal[3] = {n.x, n.y, n.z};
        std::memcpy(dst, normal, 12);
        std::memcpy(dst + 12, p, 36);
    }
    return out;
}

} // namespace resintinker::core
