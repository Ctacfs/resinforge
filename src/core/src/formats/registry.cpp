#include "resinforge/core/formats/registry.hpp"

#include "resinforge/core/formats/anycubic.hpp"

#include <algorithm>
#include <cctype>

namespace resinforge::core::formats {
namespace {

class AnycubicWriter final : public FormatWriter
{
public:
    std::optional<std::string> write(const FormatInfo& format, const ExportRequest& request,
                                     std::vector<std::uint8_t>& out, SliceProgress* progress,
                                     std::stop_token stop) const override
    {
        anycubic::ExportInput in;
        in.layers = request.layers;
        in.resin = request.resin;
        in.printer = request.printer;
        in.printer.outputFormat = format.id;
        in.stats = request.stats;
        in.version = request.version;
        if (!request.softwareVersion.empty()) {
            in.softwareVersion = request.softwareVersion;
        }
        return anycubic::write(in, out, progress, stop);
    }
};

std::string lower(std::string_view s)
{
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return out;
}

} // namespace

const std::vector<FormatInfo>& outputFormats()
{
    static const std::vector<FormatInfo> formats = [] {
        std::vector<FormatInfo> list;
        for (const anycubic::Machine& m : anycubic::machines()) {
            list.push_back({std::string(m.extension), std::string(m.printers), "anycubic", m.versions,
                            m.defaultVersion, m.extension != "pwma"});
        }
        return list;
    }();
    return formats;
}

const FormatInfo* findFormat(std::string_view id)
{
    std::string key = lower(id);
    if (!key.empty() && key.front() == '.') {
        key.erase(0, 1);
    }
    for (const FormatInfo& f : outputFormats()) {
        if (f.id == key) {
            return &f;
        }
    }
    return nullptr;
}

const FormatWriter& writerFor(const FormatInfo& /*format*/)
{
    // One family so far; a second family selects its writer by FormatInfo::family.
    static const AnycubicWriter anycubicWriter;
    return anycubicWriter;
}

std::uint32_t versionFor(const FormatInfo& format, const PrinterProfile& printer)
{
    return printer.formatVersion != 0 ? printer.formatVersion : format.defaultVersion;
}

bool supportsVersion(const FormatInfo& format, std::uint32_t version)
{
    return std::find(format.versions.begin(), format.versions.end(), version) != format.versions.end();
}

} // namespace resinforge::core::formats
