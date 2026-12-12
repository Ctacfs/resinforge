#include "resintinker/core/prusa_ini.hpp"

#include "resintinker/core/formats/registry.hpp"

#include <algorithm>
#include <regex>
#include <cmath>
#include <functional>
#include <locale>
#include <map>
#include <set>
#include <sstream>

namespace resintinker::core {
namespace {

constexpr std::string_view kExtPrefix = "resintinker.";
constexpr std::string_view kLegacyExtPrefix = "resinforge."; // files exported before the rename (ResinForge)

struct Section
{
    std::map<std::string, std::string> keys;
    std::map<std::string, std::string> ext; // resintinker.* (or legacy resinforge.*) without the prefix
    std::set<std::string> extCurrent;       // keys set by a resintinker.* line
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
std::string joinList(const std::vector<std::string>& items)
{
    std::string out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        std::string q;
        for (char ch : items[i]) {
            if (ch != '"' && ch != '\n') {
                q += ch;
            }
        }
        out += (i ? ";\"" : "\"") + q + "\"";
    }
    return out;
}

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

struct Kind
{
    std::map<std::string, Section> sections; // [<kind>:<name>]
    std::vector<std::string> order;
};

struct Parsed
{
    Section global;
    std::map<std::string, Kind> kinds; // "printer", "sla_material", ...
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
            const bool isCurrent = body.substr(0, kExtPrefix.size()) == kExtPrefix;
            const bool legacy = body.substr(0, kLegacyExtPrefix.size()) == kLegacyExtPrefix;
            const auto eq = body.find('=');
            if ((isCurrent || legacy) && eq != std::string_view::npos) {
                const std::size_t n = isCurrent ? kExtPrefix.size() : kLegacyExtPrefix.size();
                const std::string key(trim(body.substr(n, eq - n)));
                // A current line wins over a legacy one, whatever their order.
                if (isCurrent || !current->extCurrent.contains(key)) {
                    current->ext[key] = unescape(trim(body.substr(eq + 1)));
                }
                if (isCurrent) {
                    current->extCurrent.insert(key);
                }
            }
            continue;
        }
        if (line.front() == '[' && line.back() == ']') {
            const std::string_view header = line.substr(1, line.size() - 2);
            static Section discard;
            const auto colon = header.find(':');
            if (colon != std::string_view::npos) {
                Kind& kind = p.kinds[std::string(trim(header.substr(0, colon)))];
                const std::string name(trim(header.substr(colon + 1)));
                if (!kind.sections.count(name)) {
                    kind.order.push_back(name);
                }
                current = &kind.sections[name];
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
Section resolve(const Kind& kind, const std::string& name, std::set<std::string>& visiting)
{
    Section out;
    const auto it = kind.sections.find(name);
    if (it == kind.sections.end() || !visiting.insert(name).second) {
        return out;
    }
    const Section& own = it->second;
    if (const auto inh = own.keys.find("inherits"); inh != own.keys.end()) {
        for (const auto& parent : splitList(inh->second)) {
            Section base = resolve(kind, parent, visiting);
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
    } else if (std::smatch m; !p.notes.empty() && std::regex_search(p.notes, m, std::regex("FILEFORMAT_([A-Za-z0-9]+)")) &&
               formats::findFormat(m[1].str())) {
        // UVtools' printer profiles name the format and version in the notes: FILEFORMAT_PM3N, FILEVERSION_517.
        const formats::FormatInfo* f = formats::findFormat(m[1].str());
        p.outputFormat = f->id;
        if (std::smatch vm; std::regex_search(p.notes, vm, std::regex("FILEVERSION_([0-9]+)"))) {
            const auto version = std::uint32_t(std::stoul(vm[1].str()));
            if (formats::supportsVersion(*f, version)) {
                p.formatVersion = version;
            }
        }
    } else {
        r.defaulted.emplace_back("outputFormat");
    }
    if (const auto e = s.ext.find("format_version"); e != s.ext.end()) {
        try {
            p.formatVersion = std::uint32_t(std::stoul(e->second));
        } catch (const std::exception&) {
            r.ignoredKeys.emplace_back("resintinker.format_version");
        }
    }
    if (const auto e = s.ext.find("unsupported_resin_options"); e != s.ext.end()) {
        p.unsupportedResinFields.clear();
        for (const std::string& item : splitList(e->second)) { // "option" or "option:replacement"
            const auto colon = item.find(':');
            p.unsupportedResinFields[item.substr(0, colon)] =
                colon == std::string::npos ? std::string() : item.substr(colon + 1);
        }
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
    static const Kind kNone;
    const auto kindIt = parsed.kinds.find("printer");
    const Kind& printers = kindIt == parsed.kinds.end() ? kNone : kindIt->second;
    for (const auto& name : printers.order) {
        if (!name.empty() && name.front() == '*') {
            continue; // abstract parent
        }
        std::set<std::string> visiting;
        const Section s = resolve(printers, name, visiting);
        if (isSla(s)) {
            result.printers.push_back(convert(s, name, fallbackName));
        }
    }
    if (result.printers.empty() && isSla(parsed.global)) {
        result.printers.push_back(convert(parsed.global, {}, fallbackName));
    }
    if (result.printers.empty()) {
        const bool fff = parsed.global.keys.count("printer_technology") || !printers.order.empty();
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
    o << "# generated by ResinTinker\n";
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
    o << "; resintinker.format = 1\n";
    o << "; resintinker.vendor = " << escape(p.vendor) << "\n";
    o << "; resintinker.output_format = " << escape(p.outputFormat) << "\n";
    if (p.formatVersion != 0) {
        o << "; resintinker.format_version = " << p.formatVersion << "\n";
    }
    std::vector<std::string> unsupported;
    for (const auto& [k, v] : p.unsupportedResinFields) {
        unsupported.push_back(v.empty() ? k : k + ":" + v);
    }
    o << "; resintinker.unsupported_resin_options = " << escape(joinList(unsupported)) << "\n";
    return o.str();
}

} // namespace resintinker::core

// ---------------------------------------------------------------------------------------------------------
// Resins (SLA materials)

namespace resintinker::core {
namespace {

struct NoteKey
{
    const char* key;
    const char* field; // resin number field
};
// PrusaSlicer's Anycubic profiles keep motion values as KEY=VALUE lines in material_notes.
constexpr NoteKey kNoteKeys[] = {
    {"LIFT_DISTANCE", "normalLiftHeightMm"},
    {"LIFT_SPEED", "normalLiftSpeedMmS"},
    {"RETRACT_SPEED", "retractSpeedMmS"},
    {"BOTTOM_LIFT_DISTANCE", "bottomLiftHeightMm"},
    {"BOTTOM_LIFT_SPEED", "bottomLiftSpeedMmS"},
    {"DELAY_BEFORE_EXPOSURE", "normalLightOffS"},
    {"ANTIALIASING", "antiAliasing"},
};

ImportedResin convertResin(const Section& s, std::string_view sectionName, std::string_view fallbackName)
{
    static const std::set<std::string> kConsumed{"printer_technology",
                                                 "sla_material_settings_id",
                                                 "exposure_time",
                                                 "initial_exposure_time",
                                                 "layer_height",
                                                 "initial_layer_height",
                                                 "faded_layers",
                                                 "material_vendor",
                                                 "material_type",
                                                 "material_colour",
                                                 "material_notes",
                                                 "compatible_printers",
                                                 "inherits"};
    ImportedResin r;
    ResinProfile& p = r.profile;
    p = genericMono4KResin();
    p.vendor.clear();
    p.materialType.clear();
    p.colour.clear();
    p.notes.clear();
    p.bestFor.clear();
    std::set<std::string> provided;
    auto get = [&](const char* key) -> const std::string* {
        const auto it = s.keys.find(key);
        return it == s.keys.end() ? nullptr : &it->second;
    };
    auto setNumber = [&](const char* field, std::string_view text) {
        double v = 0;
        if (const auto* f = findResinNumberField(field); f && parseDouble(text, v)) {
            f->set(p, v);
            provided.insert(field);
        }
    };
    if (const std::string* v = get("exposure_time")) {
        setNumber("normalExposureS", *v);
    }
    if (const std::string* v = get("initial_exposure_time")) {
        setNumber("bottomExposureS", *v);
    }
    if (const std::string* v = get("layer_height")) {
        setNumber("layerHeightMm", *v);
    } else if (const std::string* v2 = get("initial_layer_height")) {
        setNumber("layerHeightMm", *v2);
    }
    if (const std::string* v = get("faded_layers")) {
        setNumber("transitionLayers", *v);
    }
    if (const std::string* v = get("sla_material_settings_id"); v && !unescape(*v).empty()) {
        p.name = unescape(*v);
    } else {
        p.name = std::string(sectionName.empty() ? fallbackName : sectionName);
    }
    if (const std::string* v = get("material_vendor")) {
        p.vendor = unescape(*v);
    }
    if (const std::string* v = get("material_type")) {
        p.materialType = unescape(*v);
    }
    if (const std::string* v = get("material_colour")) {
        p.colour = unescape(*v);
    }
    if (const std::string* v = get("compatible_printers")) {
        p.bestFor = splitList(*v);
    }
    if (const std::string* v = get("material_notes")) {
        // Split off recognized KEY=VALUE lines; keep the rest as notes.
        std::string rest;
        std::istringstream lines(unescape(*v));
        std::string line;
        while (std::getline(lines, line)) {
            const auto eq = line.find('=');
            bool used = false;
            if (eq != std::string::npos) {
                const std::string key(trim(std::string_view(line).substr(0, eq)));
                for (const auto& nk : kNoteKeys) {
                    if (key == nk.key) {
                        setNumber(nk.field, trim(std::string_view(line).substr(eq + 1)));
                        used = true;
                    }
                }
            }
            if (!used) {
                rest += (rest.empty() ? "" : "\n") + line;
            }
        }
        p.notes = std::string(trim(rest));
    }
    // ResinTinker extension lines.
    for (const auto& [k, v] : s.ext) {
        if (k == "best_for") {
            p.bestFor = splitList(v);
        } else if (const auto* f = findResinNumberField(k)) {
            setNumber(f->key, v);
        }
    }
    defaultMissingTwoStage(p, [&provided](std::string_view key) { return provided.count(std::string(key)) > 0; });
    for (const auto& f : resinNumberFields()) {
        if (!provided.count(f.key)) {
            r.defaulted.emplace_back(f.key);
        }
    }
    for (const auto& k : s.order) {
        if (!kConsumed.count(k)) {
            r.ignoredKeys.push_back(k);
        }
    }
    return r;
}

bool looksLikeMaterial(const Section& s)
{
    return s.keys.count("exposure_time") || s.keys.count("initial_exposure_time") ||
           s.keys.count("sla_material_settings_id");
}

} // namespace

ResinImport importPrusaResins(std::string_view text, std::string_view fallbackName)
{
    ResinImport result;
    const Parsed parsed = parse(text);
    if (const auto it = parsed.kinds.find("sla_material"); it != parsed.kinds.end()) {
        for (const auto& name : it->second.order) {
            if (!name.empty() && name.front() == '*') {
                continue;
            }
            std::set<std::string> visiting;
            const Section s = resolve(it->second, name, visiting);
            if (looksLikeMaterial(s)) {
                result.resins.push_back(convertResin(s, name, fallbackName));
            }
        }
    }
    if (result.resins.empty() && looksLikeMaterial(parsed.global)) {
        result.resins.push_back(convertResin(parsed.global, {}, fallbackName));
    }
    if (result.resins.empty()) {
        result.error = "The file contains no SLA material (resin) settings.";
    }
    return result;
}

std::string exportPrusaResin(const ResinProfile& p)
{
    std::ostringstream o;
    o.imbue(std::locale::classic());
    std::string notes = p.notes;
    auto note = [&](const char* key, double v) {
        notes += (notes.empty() ? "" : "\n") + std::string(key) + "=" + formatDouble(v);
    };
    note("LIFT_DISTANCE", p.normalLiftHeightMm);
    note("LIFT_SPEED", p.normalLiftSpeedMmS);
    note("RETRACT_SPEED", p.retractSpeedMmS);
    note("BOTTOM_LIFT_DISTANCE", p.bottomLiftHeightMm);
    note("BOTTOM_LIFT_SPEED", p.bottomLiftSpeedMmS);
    note("DELAY_BEFORE_EXPOSURE", p.normalLightOffS);
    note("ANTIALIASING", p.antiAliasing);
    o << "# generated by ResinTinker\n";
    o << "printer_technology = SLA\n";
    o << "sla_material_settings_id = " << escape(p.name) << "\n";
    o << "material_vendor = " << escape(p.vendor) << "\n";
    o << "material_type = " << escape(p.materialType) << "\n";
    o << "material_colour = " << escape(p.colour) << "\n";
    o << "material_notes = " << escape(notes) << "\n";
    o << "exposure_time = " << formatDouble(p.normalExposureS) << "\n";
    o << "initial_exposure_time = " << formatDouble(p.bottomExposureS) << "\n";
    o << "initial_layer_height = " << formatDouble(p.layerHeightMm) << "\n";
    o << "layer_height = " << formatDouble(p.layerHeightMm) << "\n";
    o << "faded_layers = " << p.transitionLayers << "\n";
    o << "; resintinker.format = 1\n";
    o << "; resintinker.bottomLayers = " << p.bottomLayers << "\n";
    o << "; resintinker.bottomLightOffS = " << formatDouble(p.bottomLightOffS) << "\n";
    // Not compatible_printers: PrusaSlicer would hide the material for printers named differently there.
    o << "; resintinker.best_for = " << escape(joinList(p.bestFor)) << "\n";
    // No PrusaSlicer equivalent in the material (its corrections live in the printer): extension lines.
    o << "; resintinker.xyCompensationMm = " << formatDouble(p.xyCompensationMm) << "\n";
    o << "; resintinker.elephantFootMm = " << formatDouble(p.elephantFootMm) << "\n";
    for (const char* key : {"bottomLift2HeightMm", "bottomLift2SpeedMmS", "bottomRetractSpeedMmS",
                            "bottomRetract2HeightMm", "bottomRetract2SpeedMmS", "normalLift2HeightMm",
                            "normalLift2SpeedMmS", "normalRetract2HeightMm", "retract2SpeedMmS"}) {
        o << "; resintinker." << key << " = " << formatDouble(findResinNumberField(key)->get(p)) << "\n";
    }
    return o.str();
}

} // namespace resintinker::core
