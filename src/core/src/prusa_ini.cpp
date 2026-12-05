#include "resinforge/core/prusa_ini.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <locale>
#include <map>
#include <set>
#include <sstream>

namespace resinforge::core {
namespace {

constexpr std::string_view kExtPrefix = "resinforge.";

struct Section
{
    std::map<std::string, std::string> keys;
    std::map<std::string, std::string> ext; // resinforge.* without the prefix
    std::vector<std::string> order;         // key order, for reporting
};

std::string_view trim(std::string_view s)
{
    const auto b = s.find_first_not_of(" \t\r");
    if (b == std::string_view::npos) {
        return {};
    }
    const auto e = s.find_last_not_of(" \t\r");
    return s.substr(b, e - b + 1);
}

std::string unescape(std::string_view v)
{
    if (v.size() >= 2 && v.front() == '"' && v.back() == '"' && v.find("\";\"") == std::string_view::npos) {
        v = v.substr(1, v.size() - 2);
    }
    std::string out;
    out.reserve(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (v[i] == '\\' && i + 1 < v.size()) {
            const char n = v[++i];
            out += n == 'n' ? '\n' : (n == 'r' ? '\r' : (n == 't' ? '\t' : n));
        } else {
            out += v[i];
        }
    }
    return out;
}

std::string escape(std::string_view v)
{
    std::string out;
    for (char c : v) {
        switch (c) {
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            break;
        default:
            out += c;
        }
    }
    return out;
}

bool parseDouble(std::string_view s, double& out)
{
    s = trim(s);
    if (s.empty()) {
        return false;
    }
    std::istringstream in{std::string(s)};
    in.imbue(std::locale::classic());
    in >> out;
    return in && in.peek() == std::char_traits<char>::eof() && std::isfinite(out);
}

bool parseInt(std::string_view s, int& out)
{
    double d = 0;
    if (!parseDouble(s, d) || d != std::floor(d) || std::abs(d) > 1e9) {
        return false;
    }
    out = static_cast<int>(d);
    return true;
}

std::string formatDouble(double v)
{
    std::ostringstream o;
    o.imbue(std::locale::classic());
    o.precision(12);
    o << v;
    return o.str();
}

// "a;b" / "\"a\";\"b\"" -> {a, b}
std::vector<std::string> splitList(std::string_view v)
{
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start <= v.size()) {
        const auto end = v.find(';', start);
        std::string_view item =
            trim(v.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
        if (item.size() >= 2 && item.front() == '"' && item.back() == '"') {
            item = item.substr(1, item.size() - 2);
        }
        if (!item.empty()) {
            out.emplace_back(item);
        }
        if (end == std::string_view::npos) {
            break;
        }
        start = end + 1;
    }
    return out;
}

struct Parsed
{
    Section global;
    std::map<std::string, Section> printers; // [printer:<name>]
    std::vector<std::string> printerOrder;
};

Parsed parse(std::string_view text)
{
    Parsed p;
    Section* current = &p.global;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        const auto nl = text.find('\n', pos);
        std::string_view line =
            trim(text.substr(pos, nl == std::string_view::npos ? std::string_view::npos : nl - pos));
        pos = nl == std::string_view::npos ? text.size() + 1 : nl + 1;
        if (line.empty()) {
            continue;
        }
        if (line.front() == ';' || line.front() == '#') {
            std::string_view body = trim(line.substr(1));
            if (body.substr(0, kExtPrefix.size()) == kExtPrefix) {
                const auto eq = body.find('=');
                if (eq != std::string_view::npos) {
                    current->ext[std::string(trim(body.substr(kExtPrefix.size(), eq - kExtPrefix.size())))] =
                        unescape(trim(body.substr(eq + 1)));
                }
            }
            continue;
        }
        if (line.front() == '[' && line.back() == ']') {
            const std::string_view header = line.substr(1, line.size() - 2);
            static constexpr std::string_view kPrinter = "printer:";
            static Section discard;
            if (header.substr(0, kPrinter.size()) == kPrinter) {
                const std::string name(trim(header.substr(kPrinter.size())));
                if (!p.printers.count(name)) {
                    p.printerOrder.push_back(name);
                }
                current = &p.printers[name];
            } else {
                discard = {};
                current = &discard;
            }
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string_view::npos) {
            continue;
        }
        const std::string key(trim(line.substr(0, eq)));
        if (!current->keys.count(key)) {
            current->order.push_back(key);
        }
        current->keys[key] = std::string(trim(line.substr(eq + 1)));
    }
    return p;
}

// Own keys over the inherited ones (parents in order, later parents override earlier ones).
Section resolve(const Parsed& p, const std::string& name, std::set<std::string>& visiting)
{
    Section out;
    const auto it = p.printers.find(name);
    if (it == p.printers.end() || !visiting.insert(name).second) {
        return out;
    }
    const Section& own = it->second;
    if (const auto inh = own.keys.find("inherits"); inh != own.keys.end()) {
        for (const auto& parent : splitList(inh->second)) {
            Section base = resolve(p, parent, visiting);
            for (auto& k : base.order) {
                if (!out.keys.count(k)) {
                    out.order.push_back(k);
                }
                out.keys[k] = base.keys[k];
            }
            for (auto& [k, v] : base.ext) {
                out.ext[k] = v;
            }
        }
    }
    for (const auto& k : own.order) {
        if (!out.keys.count(k)) {
            out.order.push_back(k);
        }
        out.keys[k] = own.keys.at(k);
    }
    for (const auto& [k, v] : own.ext) {
        out.ext[k] = v;
    }
    visiting.erase(name);
    return out;
}

bool isSla(const Section& s)
{
    const auto it = s.keys.find("printer_technology");
    return it != s.keys.end() && unescape(it->second) == "SLA";
}

ImportedPrinter convert(const Section& s, std::string_view sectionName, std::string_view fallbackName)
{
    static const std::set<std::string> kConsumed{
        "printer_technology", "printer_settings_id", "printer_model",    "printer_notes",
        "display_pixels_x",   "display_pixels_y",    "display_width",    "display_height",
        "max_print_height",   "display_mirror_x",    "display_mirror_y", "display_orientation",
        "sla_archive_format", "bed_shape",           "inherits"};
    const PrinterProfile def = photonMono4K();
    ImportedPrinter r;
    PrinterProfile& p = r.profile;
    p = def;
    p.vendor.clear();
    p.model.clear();
    p.notes.clear();
    auto get = [&](const char* key) -> const std::string* {
        const auto it = s.keys.find(key);
        return it == s.keys.end() ? nullptr : &it->second;
    };
    auto readInt = [&](const char* key, int& field, const char* fieldName) {
        const std::string* v = get(key);
        if (!v || !parseInt(*v, field)) {
            r.defaulted.emplace_back(fieldName);
        }
    };
    auto readDouble = [&](const char* key, double& field, const char* fieldName) {
        const std::string* v = get(key);
        if (!v || !parseDouble(*v, field)) {
            r.defaulted.emplace_back(fieldName);
        }
    };
    auto readBool = [&](const char* key, bool& field) {
        if (const std::string* v = get(key)) {
            field = trim(*v) == "1";
        }
    };
    readInt("display_pixels_x", p.resolutionX, "resolutionX");
    readInt("display_pixels_y", p.resolutionY, "resolutionY");
    readDouble("display_width", p.screenWidthMm, "screenWidthMm");
    readDouble("display_height", p.screenDepthMm, "screenDepthMm");
    readDouble("max_print_height", p.buildHeightMm, "buildHeightMm");
    readBool("display_mirror_x", p.mirrorX);
    readBool("display_mirror_y", p.mirrorY);
    if (const std::string* v = get("display_orientation")) {
        p.orientation = unescape(*v) == "portrait" ? ImageOrientation::Portrait : ImageOrientation::Landscape;
    }
    if (const std::string* v = get("printer_settings_id"); v && !unescape(*v).empty()) {
        p.name = unescape(*v);
    } else if (!sectionName.empty()) {
        p.name = std::string(sectionName);
    } else {
        p.name = std::string(fallbackName);
    }
    if (const std::string* v = get("printer_model")) {
        p.model = unescape(*v);
    }
    if (const std::string* v = get("printer_notes")) {
        p.notes = unescape(*v);
    }
    if (const auto e = s.ext.find("vendor"); e != s.ext.end()) {
        p.vendor = e->second;
    }
    const auto& known = knownOutputFormats();
    if (const auto e = s.ext.find("output_format"); e != s.ext.end() && !e->second.empty()) {
        p.outputFormat = e->second;
    } else if (const std::string* v = get("sla_archive_format");
               v && std::find(known.begin(), known.end(), unescape(*v)) != known.end()) {
        p.outputFormat = unescape(*v);
    } else {
        r.defaulted.emplace_back("outputFormat");
    }
    for (const auto& k : s.order) {
        if (!kConsumed.count(k)) {
            r.ignoredKeys.push_back(k);
        }
    }
    return r;
}

} // namespace

bool prusaKnowsArchiveFormat(std::string_view format)
{
    static constexpr std::string_view kFormats[] = {"SL1", "SL1SVG", "pwmx", "pwmo", "pwms"};
    return std::find(std::begin(kFormats), std::end(kFormats), format) != std::end(kFormats);
}

PrinterImport importPrusaPrinters(std::string_view text, std::string_view fallbackName)
{
    PrinterImport result;
    const Parsed parsed = parse(text);
    for (const auto& name : parsed.printerOrder) {
        if (!name.empty() && name.front() == '*') {
            continue; // abstract parent
        }
        std::set<std::string> visiting;
        const Section s = resolve(parsed, name, visiting);
        if (isSla(s)) {
            result.printers.push_back(convert(s, name, fallbackName));
        }
    }
    if (result.printers.empty() && isSla(parsed.global)) {
        result.printers.push_back(convert(parsed.global, {}, fallbackName));
    }
    if (result.printers.empty()) {
        const bool fff = parsed.global.keys.count("printer_technology") || !parsed.printers.empty();
        result.error = fff ? "The file contains no SLA printer (only FFF or other settings)."
                           : "The file is not a PrusaSlicer configuration with an SLA printer.";
    }
    return result;
}

std::string exportPrusaPrinter(const PrinterProfile& p)
{
    std::ostringstream o;
    o.imbue(std::locale::classic());
    const std::string w = formatDouble(p.screenWidthMm), d = formatDouble(p.screenDepthMm);
    o << "# generated by ResinForge\n";
    o << "printer_technology = SLA\n";
    o << "printer_settings_id = " << escape(p.name) << "\n";
    o << "printer_model = " << escape(p.model) << "\n";
    o << "printer_notes = " << escape(p.notes) << "\n";
    o << "display_pixels_x = " << p.resolutionX << "\n";
    o << "display_pixels_y = " << p.resolutionY << "\n";
    o << "display_width = " << w << "\n";
    o << "display_height = " << d << "\n";
    o << "display_mirror_x = " << (p.mirrorX ? 1 : 0) << "\n";
    o << "display_mirror_y = " << (p.mirrorY ? 1 : 0) << "\n";
    o << "display_orientation = " << (p.orientation == ImageOrientation::Portrait ? "portrait" : "landscape")
      << "\n";
    o << "bed_shape = 0x0," << w << "x0," << w << "x" << d << ",0x" << d << "\n";
    o << "max_print_height = " << formatDouble(p.buildHeightMm) << "\n";
    o << "sla_archive_format = "
      << (prusaKnowsArchiveFormat(p.outputFormat) ? p.outputFormat : std::string("SL1")) << "\n";
    o << "; resinforge.format = 1\n";
    o << "; resinforge.vendor = " << escape(p.vendor) << "\n";
    o << "; resinforge.output_format = " << escape(p.outputFormat) << "\n";
    return o.str();
}

} // namespace resinforge::core
