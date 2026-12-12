#include "resintinker/core/formats/registry.hpp"

#include "resintinker/core/formats/anycubic.hpp"
#include "resintinker/core/formats/ctb.hpp"

#include <algorithm>
#include <cctype>

namespace resintinker::core::formats {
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

class CtbWriter final : public FormatWriter
{
public:
    std::optional<std::string> write(const FormatInfo& /*format*/, const ExportRequest& request,
                                     std::vector<std::uint8_t>& out, SliceProgress* progress,
                                     std::stop_token stop) const override
    {
        ctb::ExportInput in;
        in.layers = request.layers;
        in.resin = request.resin;
        in.printer = request.printer;
        in.stats = request.stats;
        in.version = request.version;
        return ctb::write(in, out, progress, stop);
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
            FormatInfo f;
            f.id = std::string(m.extension);
            f.printers = std::string(m.printers);
            f.family = "anycubic";
            f.versions = m.versions;
            f.defaultVersion = m.defaultVersion;
            f.experimental = m.extension != "pwma";
            f.displayName = std::string(m.extension);
            list.push_back(std::move(f));
        }
        FormatInfo ctbFormat;
        ctbFormat.id = "ctb";
        ctbFormat.printers = "ChiTu boards (Elegoo Mars 2 Pro, …)";
        ctbFormat.family = "ctb";
        ctbFormat.versions = ctb::versions();
        ctbFormat.defaultVersion = ctb::kDefaultVersion;
        ctbFormat.displayName = "CTB";
        ctbFormat.unsupportedFor = &ctb::unsupportedFor;
        list.push_back(std::move(ctbFormat));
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

const FormatWriter& writerFor(const FormatInfo& format)
{
    static const AnycubicWriter anycubicWriter;
    static const CtbWriter ctbWriter;
    if (format.family == "ctb") {
        return ctbWriter;
    }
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

std::map<std::string, std::string> formatUnsupported(const PrinterProfile& printer)
{
    const FormatInfo* f = findFormat(printer.outputFormat);
    if (!f || !f->unsupportedFor) {
        return {};
    }
    return f->unsupportedFor(versionFor(*f, printer));
}

PrinterProfile effectivePrinter(const PrinterProfile& printer)
{
    PrinterProfile p = printer;
    for (auto& [key, replacement] : formatUnsupported(printer)) {
        p.unsupportedResinFields.emplace(key, replacement); // keeps the profile's own entry
    }
    return p;
}

} // namespace resintinker::core::formats
