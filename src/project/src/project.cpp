#include "resintinker/project/project.hpp"

#include "resintinker/settings/printerprofilestore.hpp"
#include "resintinker/settings/resinprofilestore.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <cmath>
#include <set>

namespace resintinker::project {

namespace {
const QString kFormatName = QStringLiteral("resintinker-project");
// Projects saved before the rename (ResinForge, up to 0.1.0-alpha.5): same format, other name.
const QString kLegacyFormatName = QStringLiteral("resinforge-project");

QJsonArray vec3(const core::Vec3d& v)
{
    return {v.x, v.y, v.z};
}
bool readVec3(const QJsonValue& v, core::Vec3d& out)
{
    const QJsonArray a = v.toArray();
    if (a.size() != 3) {
        return false;
    }
    out = {a[0].toDouble(), a[1].toDouble(), a[2].toDouble()};
    return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
}

QString unitName(core::ModelUnit u)
{
    switch (u) {
    case core::ModelUnit::Centimeter:
        return QStringLiteral("cm");
    case core::ModelUnit::Inch:
        return QStringLiteral("inch");
    case core::ModelUnit::Millimeter:
        break;
    }
    return QStringLiteral("mm");
}

core::ModelUnit unitFromName(const QString& s)
{
    if (s == QLatin1String("cm")) {
        return core::ModelUnit::Centimeter;
    }
    if (s == QLatin1String("inch")) {
        return core::ModelUnit::Inch;
    }
    return core::ModelUnit::Millimeter;
}

QJsonObject profileToJson(const ProfileRecord& p)
{
    return {{QStringLiteral("id"), p.id},
            {QStringLiteral("name"), p.name},
            {QStringLiteral("checksum"), p.checksum},
            {QStringLiteral("values"), p.values}};
}

ProfileRecord profileFromJson(const QJsonObject& o)
{
    ProfileRecord p;
    p.id = o.value(QStringLiteral("id")).toString();
    p.name = o.value(QStringLiteral("name")).toString();
    p.checksum = o.value(QStringLiteral("checksum")).toString();
    p.values = o.value(QStringLiteral("values")).toObject();
    return p;
}

// Canonical text: QJsonObject keeps keys sorted; compact output has a fixed number format.
QString checksumOf(const QJsonObject& o)
{
    const QByteArray canonical = QJsonDocument(o).toJson(QJsonDocument::Compact);
    return QString::fromLatin1(QCryptographicHash::hash(canonical, QCryptographicHash::Sha256).toHex());
}

QString number(double v)
{
    return QString::number(v, 'g', 10);
}
QString yesNo(bool b)
{
    return b ? QStringLiteral("yes") : QStringLiteral("no");
}
} // namespace

QJsonObject placementToJson(const core::Placement& p)
{
    QJsonArray base;
    for (const auto& row : p.base.m) {
        for (double v : row) {
            base.push_back(v);
        }
    }
    return {{QStringLiteral("unit"), unitName(p.unit)},
            {QStringLiteral("base"), base},
            {QStringLiteral("rotation"), vec3(p.rotationDeg)},
            {QStringLiteral("scale"), vec3(p.scale)},
            {QStringLiteral("position"), QJsonArray{p.position.x, p.position.y}},
            {QStringLiteral("elevation"), p.elevation},
            {QStringLiteral("keepOnPlate"), p.keepOnPlate}};
}

namespace {
QJsonObject tipToJson(const core::SupportTip& t)
{
    return {{QStringLiteral("p"), vec3(t.point)}, {QStringLiteral("n"), vec3(t.normal)}};
}
bool tipFromJson(const QJsonObject& o, core::SupportTip& t)
{
    return readVec3(o.value(QStringLiteral("p")), t.point) &&
           readVec3(o.value(QStringLiteral("n")), t.normal);
}
} // namespace

QJsonObject supportsToJson(const core::SupportSet& set)
{
    QJsonArray items;
    for (const core::Support& s : set.supports) {
        QJsonObject params;
        for (const auto& f : core::supportFields()) {
            params.insert(QString::fromLatin1(f.key), s.params.*f.member);
        }
        QJsonObject o{{QStringLiteral("id"), static_cast<qint64>(s.id)},
                      {QStringLiteral("kind"), s.kind == core::SupportKind::Bridge
                                                   ? QStringLiteral("bridge")
                                                   : QStringLiteral("column")},
                      {QStringLiteral("a"), tipToJson(s.a)},
                      {QStringLiteral("params"), params}};
        if (s.kind == core::SupportKind::Bridge) {
            o.insert(QStringLiteral("b"), tipToJson(s.b));
        }
        if (s.trunkTop) {
            o.insert(QStringLiteral("trunkTop"), vec3(*s.trunkTop));
        }
        if (!s.branches.empty()) {
            QJsonArray branches;
            for (const core::SupportBranch& b : s.branches) {
                QJsonObject bo = tipToJson(b.tip);
                bo.insert(QStringLiteral("depth"), b.nodeDepth);
                branches.push_back(bo);
            }
            o.insert(QStringLiteral("branches"), branches);
        }
        items.push_back(o);
    }
    return {{QStringLiteral("items"), items},
            {QStringLiteral("nextId"), static_cast<qint64>(set.nextId)},
            {QStringLiteral("changedAfterSupports"), set.changedAfterSupports}};
}

QJsonObject hollowToJson(const core::HollowState& state)
{
    QJsonArray holes;
    for (const core::DrainHole& h : state.holes) {
        QJsonObject o = tipToJson(h.at);
        o.insert(QStringLiteral("id"), qint64(h.id));
        o.insert(QStringLiteral("diameter"), h.diameter);
        o.insert(QStringLiteral("depth"), h.depth);
        if (h.through) {
            o.insert(QStringLiteral("through"), true);
        }
        if (h.offset != 0.0) {
            o.insert(QStringLiteral("offset"), h.offset);
        }
        if (h.axis) {
            o.insert(QStringLiteral("axis"), vec3(*h.axis));
        }
        if (!h.channels.empty()) {
            QJsonArray channels;
            for (const core::SupportTip& c : h.channels) {
                channels.push_back(tipToJson(c));
            }
            o.insert(QStringLiteral("channels"), channels);
        }
        holes.push_back(o);
    }
    const core::InfillSettings& f = state.infill;
    const QJsonObject infill{{QStringLiteral("enabled"), f.enabled},
                             {QStringLiteral("cell"), f.cellMm},
                             {QStringLiteral("strut"), f.strutMm},
                             {QStringLiteral("braces"), f.braces}};
    return {{QStringLiteral("enabled"), state.enabled},
            {QStringLiteral("wall"), state.wall},
            {QStringLiteral("holes"), holes},
            {QStringLiteral("infill"), infill}};
}

bool hollowFromJson(const QJsonObject& o, core::HollowState& state)
{
    state = {};
    state.enabled = o.value(QStringLiteral("enabled")).toBool();
    const QJsonValue wall = o.value(QStringLiteral("wall"));
    if (!wall.isDouble()) {
        return false;
    }
    state.wall = wall.toDouble();
    core::HoleId maxId = 0;
    for (const QJsonValue& v : o.value(QStringLiteral("holes")).toArray()) {
        const QJsonObject ho = v.toObject();
        core::DrainHole h;
        h.id = static_cast<core::HoleId>(ho.value(QStringLiteral("id")).toInteger());
        const QJsonValue d = ho.value(QStringLiteral("diameter")), depth = ho.value(QStringLiteral("depth"));
        if (h.id == 0 || !tipFromJson(ho, h.at) || !d.isDouble() || !depth.isDouble()) {
            return false;
        }
        h.diameter = d.toDouble();
        h.depth = depth.toDouble();
        h.through = ho.value(QStringLiteral("through")).toBool(false); // older projects: Manual
        if (ho.contains(QStringLiteral("offset"))) {
            const QJsonValue off = ho.value(QStringLiteral("offset"));
            if (!off.isDouble()) {
                return false;
            }
            h.offset = off.toDouble();
        }
        if (ho.contains(QStringLiteral("axis"))) {
            core::Vec3d axis;
            if (!readVec3(ho.value(QStringLiteral("axis")), axis)) {
                return false;
            }
            h.axis = axis;
        }
        for (const QJsonValue& cv : ho.value(QStringLiteral("channels")).toArray()) {
            core::SupportTip c;
            if (!tipFromJson(cv.toObject(), c)) {
                return false;
            }
            h.channels.push_back(c);
        }
        maxId = std::max(maxId, h.id);
        state.holes.push_back(std::move(h));
    }
    state.nextId = maxId + 1;
    if (o.contains(QStringLiteral("infill"))) { // older projects: Infill off with the default values
        const QJsonObject fo = o.value(QStringLiteral("infill")).toObject();
        const QJsonValue cell = fo.value(QStringLiteral("cell")), strut = fo.value(QStringLiteral("strut"));
        if (!cell.isDouble() || !strut.isDouble()) {
            return false;
        }
        state.infill.enabled = fo.value(QStringLiteral("enabled")).toBool();
        state.infill.cellMm = cell.toDouble();
        state.infill.strutMm = strut.toDouble();
        state.infill.braces = fo.value(QStringLiteral("braces")).toBool(true);
    }
    return state.validate().empty();
}

bool supportsFromJson(const QJsonObject& o, core::SupportSet& set)
{
    set = {};
    set.changedAfterSupports = o.value(QStringLiteral("changedAfterSupports")).toBool();
    core::SupportId maxId = 0;
    for (const QJsonValue& v : o.value(QStringLiteral("items")).toArray()) {
        const QJsonObject so = v.toObject();
        core::Support s;
        s.id = static_cast<core::SupportId>(so.value(QStringLiteral("id")).toInteger());
        const QString kind = so.value(QStringLiteral("kind")).toString();
        if (kind == QLatin1String("bridge")) {
            s.kind = core::SupportKind::Bridge;
        } else if (kind != QLatin1String("column")) {
            return false;
        }
        if (s.id == 0 || !tipFromJson(so.value(QStringLiteral("a")).toObject(), s.a)) {
            return false;
        }
        if (s.kind == core::SupportKind::Bridge &&
            !tipFromJson(so.value(QStringLiteral("b")).toObject(), s.b)) {
            return false;
        }
        const QJsonObject params = so.value(QStringLiteral("params")).toObject();
        // Supports saved before bracing existed open without braces (the same layers as before).
        if (!params.contains(QStringLiteral("braceMaxLinks"))) {
            s.params.braceMaxLinks = 0;
        }
        for (const auto& f : core::supportFields()) {
            const QJsonValue pv = params.value(QLatin1String(f.key));
            if (pv.isDouble()) {
                s.params.*f.member = pv.toDouble();
            }
        }
        if (!s.params.validate().empty()) {
            return false;
        }
        if (const QJsonValue tt = so.value(QStringLiteral("trunkTop")); !tt.isUndefined()) {
            core::Vec3d top;
            if (!readVec3(tt, top)) {
                return false;
            }
            s.trunkTop = top;
        }
        for (const QJsonValue& bv : so.value(QStringLiteral("branches")).toArray()) {
            const QJsonObject bo = bv.toObject();
            core::SupportBranch b;
            const QJsonValue depth = bo.value(QStringLiteral("depth"));
            if (s.kind == core::SupportKind::Bridge || !tipFromJson(bo, b.tip) || !depth.isDouble() ||
                !std::isfinite(depth.toDouble()) || depth.toDouble() < 0) {
                return false;
            }
            b.nodeDepth = depth.toDouble();
            s.branches.push_back(b);
        }
        maxId = std::max(maxId, s.id);
        set.supports.push_back(s);
    }
    set.nextId = std::max<core::SupportId>(
        maxId + 1, static_cast<core::SupportId>(o.value(QStringLiteral("nextId")).toInteger()));
    return true;
}

QJsonObject supportPlateToJson(const core::SupportPlate& p)
{
    return {{QStringLiteral("raft"), p.raft},
            {QStringLiteral("raftMerged"), p.raftMerged},
            {QStringLiteral("raftThickness"), p.raftThickness},
            {QStringLiteral("raftMargin"), p.raftMargin},
            {QStringLiteral("raftChamfer"), p.raftChamfer},
            {QStringLiteral("lift"), p.lift}};
}

core::SupportPlate supportPlateFromJson(const QJsonObject& o)
{
    core::SupportPlate p;
    p.raft = o.value(QStringLiteral("raft")).toBool(p.raft);
    p.raftMerged = o.value(QStringLiteral("raftMerged")).toBool(p.raftMerged);
    p.raftThickness = o.value(QStringLiteral("raftThickness")).toDouble(p.raftThickness);
    p.raftMargin = o.value(QStringLiteral("raftMargin")).toDouble(p.raftMargin);
    p.raftChamfer = o.value(QStringLiteral("raftChamfer")).toDouble(p.raftChamfer);
    p.lift = o.value(QStringLiteral("lift")).toDouble(p.lift);
    p.clamp();
    return p;
}

bool placementFromJson(const QJsonObject& o, core::Placement& p)
{
    p = core::Placement{};
    p.unit = unitFromName(o.value(QStringLiteral("unit")).toString());
    const QJsonArray base = o.value(QStringLiteral("base")).toArray();
    if (base.size() != 9) {
        return false;
    }
    for (int i = 0; i < 9; ++i) {
        const double v = base[i].toDouble();
        if (!std::isfinite(v)) {
            return false;
        }
        p.base.m[static_cast<std::size_t>(i / 3)][static_cast<std::size_t>(i % 3)] = v;
    }
    const QJsonArray pos = o.value(QStringLiteral("position")).toArray();
    if (!readVec3(o.value(QStringLiteral("rotation")), p.rotationDeg) ||
        !readVec3(o.value(QStringLiteral("scale")), p.scale) || pos.size() != 2) {
        return false;
    }
    p.position = {pos[0].toDouble(), pos[1].toDouble()};
    p.elevation = o.value(QStringLiteral("elevation")).toDouble();
    p.keepOnPlate = o.value(QStringLiteral("keepOnPlate")).toBool(true);
    return std::isfinite(p.position.x) && std::isfinite(p.position.y) && std::isfinite(p.elevation);
}

QByteArray toJson(const ProjectDoc& doc)
{
    QJsonObject sources;
    for (const SourceRecord& s : doc.sources) {
        QJsonObject o{
            {QStringLiteral("kind"), s.embedded ? QStringLiteral("embedded") : QStringLiteral("linked")},
            {QStringLiteral("sha256"), s.sha256},
            {QStringLiteral("size"), static_cast<double>(s.size)},
            {QStringLiteral("extension"), s.extension}};
        if (s.embedded) {
            o.insert(QStringLiteral("entry"), s.entry);
        } else {
            o.insert(QStringLiteral("relative"), s.relative);
            o.insert(QStringLiteral("absolute"), s.absolute);
        }
        sources.insert(s.key, o);
    }
    QJsonArray models;
    for (const ModelRecord& m : doc.models) {
        QJsonObject o = placementToJson(m.placement);
        o.insert(QStringLiteral("source"), m.source);
        o.insert(QStringLiteral("name"), m.name);
        if (m.supports && !m.supports->supports.empty()) {
            o.insert(QStringLiteral("supports"), supportsToJson(*m.supports));
        }
        if (m.hollow &&
            (m.hollow->enabled || !m.hollow->holes.empty() || m.hollow->infill != core::InfillSettings{})) {
            o.insert(QStringLiteral("hollow"), hollowToJson(*m.hollow));
        }
        models.push_back(o);
    }
    QJsonObject root{{QStringLiteral("format"), kFormatName},
                     {QStringLiteral("version"), kFormatVersion},
                     {QStringLiteral("checksumVersion"), doc.checksumVersion},
                     {QStringLiteral("app"), doc.appVersion},
                     {QStringLiteral("sources"), sources},
                     {QStringLiteral("models"), models}};
    if (doc.printer.present()) {
        root.insert(QStringLiteral("printer"), profileToJson(doc.printer));
    }
    if (doc.resin.present()) {
        QJsonObject r = profileToJson(doc.resin);
        r.insert(QStringLiteral("storedChecksum"), doc.resinStoredChecksum);
        root.insert(QStringLiteral("resin"), r);
    }
    root.insert(QStringLiteral("supportPlate"), supportPlateToJson(doc.supportPlate));
    if (!doc.camera.isEmpty()) {
        root.insert(QStringLiteral("camera"), doc.camera);
    }
    {
        QJsonObject s;
        if (doc.summary.models >= 0) {
            s.insert(QStringLiteral("models"), doc.summary.models);
        }
        if (!doc.summary.printer.isEmpty()) {
            s.insert(QStringLiteral("printer"), doc.summary.printer);
        }
        if (!doc.summary.resin.isEmpty()) {
            s.insert(QStringLiteral("resin"), doc.summary.resin);
        }
        if (doc.summary.printSeconds >= 0 && doc.summary.layers >= 0) {
            s.insert(QStringLiteral("printSeconds"), doc.summary.printSeconds);
            s.insert(QStringLiteral("layers"), doc.summary.layers);
        }
        if (!s.isEmpty()) {
            root.insert(QStringLiteral("summary"), s);
        }
    }
    if (!doc.originalPath.isEmpty()) {
        root.insert(QStringLiteral("originalPath"), doc.originalPath);
    }
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

bool fromJson(const QByteArray& data, ProjectDoc& doc, QString* error)
{
    auto fail = [error](const QString& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    QJsonParseError parseError{};
    const QJsonDocument json = QJsonDocument::fromJson(data, &parseError);
    if (!json.isObject()) {
        return fail(QStringLiteral("project.json is not valid JSON (%1)").arg(parseError.errorString()));
    }
    const QJsonObject root = json.object();
    const QString format = root.value(QStringLiteral("format")).toString();
    if (format != kFormatName && format != kLegacyFormatName) {
        return fail(QStringLiteral("not a ResinTinker project"));
    }
    const int version = root.value(QStringLiteral("version")).toInt(0);
    if (version < 1) {
        return fail(QStringLiteral("project.json has no valid format version"));
    }
    if (version > kFormatVersion) {
        return fail(
            QStringLiteral("the project was saved by a newer ResinTinker (format version %1; this version "
                           "reads up to %2)")
                .arg(version)
                .arg(kFormatVersion));
    }
    doc = ProjectDoc{};
    doc.appVersion = root.value(QStringLiteral("app")).toString();
    doc.checksumVersion = root.value(QStringLiteral("checksumVersion")).toInt(kChecksumVersion);
    const QJsonObject sources = root.value(QStringLiteral("sources")).toObject();
    for (auto it = sources.begin(); it != sources.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        SourceRecord s;
        s.key = it.key();
        s.embedded = o.value(QStringLiteral("kind")).toString() == QLatin1String("embedded");
        s.sha256 = o.value(QStringLiteral("sha256")).toString();
        s.size = static_cast<qint64>(o.value(QStringLiteral("size")).toDouble());
        s.extension = o.value(QStringLiteral("extension")).toString(QStringLiteral("stl"));
        s.entry = o.value(QStringLiteral("entry")).toString();
        s.relative = o.value(QStringLiteral("relative")).toString();
        s.absolute = o.value(QStringLiteral("absolute")).toString();
        if (s.embedded ? s.entry.isEmpty() : (s.relative.isEmpty() && s.absolute.isEmpty())) {
            return fail(QStringLiteral("model source %1 has no file").arg(s.key));
        }
        doc.sources.push_back(std::move(s));
    }
    const QJsonArray models = root.value(QStringLiteral("models")).toArray();
    for (const QJsonValue& v : models) {
        const QJsonObject o = v.toObject();
        ModelRecord m;
        m.source = o.value(QStringLiteral("source")).toString();
        m.name = o.value(QStringLiteral("name")).toString();
        if (!placementFromJson(o, m.placement)) {
            return fail(QStringLiteral("model %1 has an invalid placement").arg(m.name));
        }
        if (!sources.contains(m.source)) {
            return fail(QStringLiteral("model %1 refers to an unknown source").arg(m.name));
        }
        if (o.contains(QStringLiteral("supports"))) {
            auto set = std::make_shared<core::SupportSet>();
            if (!supportsFromJson(o.value(QStringLiteral("supports")).toObject(), *set)) {
                return fail(QStringLiteral("model %1 has invalid supports").arg(m.name));
            }
            m.supports = std::move(set);
        }
        if (o.contains(QStringLiteral("hollow"))) {
            auto state = std::make_shared<core::HollowState>();
            if (!hollowFromJson(o.value(QStringLiteral("hollow")).toObject(), *state)) {
                return fail(QStringLiteral("model %1 has invalid hollow settings").arg(m.name));
            }
            m.hollow = std::move(state);
        }
        doc.models.push_back(std::move(m));
    }
    doc.printer = profileFromJson(root.value(QStringLiteral("printer")).toObject());
    const QJsonObject resin = root.value(QStringLiteral("resin")).toObject();
    doc.resin = profileFromJson(resin);
    doc.resinStoredChecksum = resin.value(QStringLiteral("storedChecksum")).toString();
    doc.supportPlate = supportPlateFromJson(root.value(QStringLiteral("supportPlate")).toObject());
    doc.camera = root.value(QStringLiteral("camera")).toObject();
    doc.originalPath = root.value(QStringLiteral("originalPath")).toString();
    {
        const QJsonObject s = root.value(QStringLiteral("summary")).toObject();
        doc.summary.models = s.value(QStringLiteral("models")).toInt(-1);
        doc.summary.printer = s.value(QStringLiteral("printer")).toString();
        doc.summary.resin = s.value(QStringLiteral("resin")).toString();
        doc.summary.printSeconds = s.value(QStringLiteral("printSeconds")).toDouble(-1);
        doc.summary.layers = s.value(QStringLiteral("layers")).toInt(-1);
        if (doc.summary.printSeconds < 0 || doc.summary.layers < 0) {
            doc.summary.printSeconds = -1;
            doc.summary.layers = -1;
        }
    }
    return true;
}

bool writeContainer(QIODevice* device, const ProjectDoc& doc, const std::vector<EmbeddedFile>& files,
                    QString* error, std::stop_token stop, std::atomic<qint64>* done)
{
    ZipWriter zip(device);
    const QByteArray json = toJson(doc);
    if (!zip.add(QString::fromLatin1(kProjectEntry), std::span<const char>(json.constData(), json.size()), 6,
                 error)) {
        return false;
    }
    std::set<QString> written;
    for (const EmbeddedFile& f : files) {
        if (stop.stop_requested()) {
            if (error) {
                *error = QStringLiteral("cancelled");
            }
            return false;
        }
        if (!f.bytes || !written.insert(f.entry).second) {
            continue;
        }
        // Level 1: STL compresses 2-3x even at the fastest level; speed matters more than size.
        if (!zip.add(f.entry, std::span<const char>(f.bytes->data(), f.bytes->size()), 1, error)) {
            return false;
        }
        if (done) {
            done->fetch_add(static_cast<qint64>(f.bytes->size()));
        }
    }
    return zip.finish(error);
}

bool Container::open(QByteArray data, QString* error)
{
    if (!m_zip.open(std::move(data), error)) {
        return false;
    }
    const auto json = m_zip.read(QString::fromLatin1(kProjectEntry), error);
    if (!json) {
        return false;
    }
    return fromJson(QByteArray(json->data(), static_cast<qsizetype>(json->size())), m_doc, error);
}

QString resolveLinked(const SourceRecord& s, const QString& projectDir)
{
    if (!s.relative.isEmpty() && !projectDir.isEmpty()) {
        const QString p = QDir(projectDir).absoluteFilePath(s.relative);
        if (QFileInfo(p).isFile()) {
            return QDir::cleanPath(p);
        }
    }
    if (!s.absolute.isEmpty() && QFileInfo(s.absolute).isFile()) {
        return s.absolute;
    }
    return {};
}

QString relativePath(const QString& projectDir, const QString& file)
{
    return QDir::fromNativeSeparators(QDir(projectDir).relativeFilePath(file));
}

QString embeddedEntry(const QString& sha256, const QString& extension)
{
    return QStringLiteral("models/%1.%2")
        .arg(sha256, extension.isEmpty() ? QStringLiteral("stl") : extension);
}

QString sha256Hex(std::span<const char> data)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(QByteArrayView(data.data(), static_cast<qsizetype>(data.size())),
                                 QCryptographicHash::Sha256)
            .toHex());
}

QJsonObject printerValues(const core::PrinterProfile& p)
{
    QJsonObject o;
    settings::PrinterTraits::write(o, p);
    return o;
}

QJsonObject resinValues(const core::ResinProfile& r)
{
    QJsonObject o;
    settings::ResinTraits::write(o, r);
    return o;
}

bool printerFromValues(const QJsonObject& o, core::PrinterProfile& p)
{
    if (o.isEmpty()) {
        return false;
    }
    p = core::PrinterProfile{};
    settings::PrinterTraits::read(o, p);
    return p.validate().empty();
}

bool resinFromValues(const QJsonObject& o, core::ResinProfile& r)
{
    if (o.isEmpty()) {
        return false;
    }
    r = core::ResinProfile{};
    settings::ResinTraits::read(o, r);
    return r.validate().empty();
}

QString printerChecksum(const core::PrinterProfile& p)
{
    QJsonObject o{{QStringLiteral("resolution"), QJsonArray{p.resolutionX, p.resolutionY}},
                  {QStringLiteral("screenMm"), QJsonArray{p.screenWidthMm, p.screenDepthMm}},
                  {QStringLiteral("buildHeightMm"), p.buildHeightMm},
                  {QStringLiteral("mirror"), QJsonArray{p.mirrorX, p.mirrorY}},
                  {QStringLiteral("portrait"), p.orientation == core::ImageOrientation::Portrait},
                  {QStringLiteral("outputFormat"), QString::fromStdString(p.outputFormat)}};
    if (p.formatVersion != 0) { // only when set: projects saved before file versions keep their checksum
        o.insert(QStringLiteral("formatVersion"), qint64(p.formatVersion));
    }
    return checksumOf(o);
}

QString resinChecksum(const core::ResinProfile& r)
{
    QJsonObject o;
    for (const core::ResinNumberField& f : core::resinNumberFields()) {
        o.insert(QString::fromLatin1(f.key), f.get(r));
    }
    return checksumOf(o);
}

std::vector<FieldDiff> printerDiff(const core::PrinterProfile& a, const core::PrinterProfile& b)
{
    std::vector<FieldDiff> out;
    auto add = [&out](const char* field, const QString& x, const QString& y) {
        if (x != y) {
            out.push_back({QString::fromLatin1(field), x, y});
        }
    };
    add("resolution", QStringLiteral("%1 × %2").arg(a.resolutionX).arg(a.resolutionY),
        QStringLiteral("%1 × %2").arg(b.resolutionX).arg(b.resolutionY));
    add("screen size", QStringLiteral("%1 × %2 mm").arg(number(a.screenWidthMm), number(a.screenDepthMm)),
        QStringLiteral("%1 × %2 mm").arg(number(b.screenWidthMm), number(b.screenDepthMm)));
    add("build height", number(a.buildHeightMm) + QStringLiteral(" mm"),
        number(b.buildHeightMm) + QStringLiteral(" mm"));
    add("mirror X", yesNo(a.mirrorX), yesNo(b.mirrorX));
    add("mirror Y", yesNo(a.mirrorY), yesNo(b.mirrorY));
    add("orientation",
        a.orientation == core::ImageOrientation::Portrait ? QStringLiteral("portrait")
                                                          : QStringLiteral("landscape"),
        b.orientation == core::ImageOrientation::Portrait ? QStringLiteral("portrait")
                                                          : QStringLiteral("landscape"));
    add("output format", QString::fromStdString(a.outputFormat), QString::fromStdString(b.outputFormat));
    auto version = [](std::uint32_t v) { return v == 0 ? QStringLiteral("default") : QString::number(v); };
    add("file version", version(a.formatVersion), version(b.formatVersion));
    return out;
}

std::vector<FieldDiff> resinDiff(const core::ResinProfile& a, const core::ResinProfile& b)
{
    std::vector<FieldDiff> out;
    for (const core::ResinNumberField& f : core::resinNumberFields()) {
        const double x = f.get(a);
        const double y = f.get(b);
        if (x != y) {
            out.push_back({QString::fromLatin1(f.key), number(x), number(y)});
        }
    }
    return out;
}

} // namespace resintinker::project
