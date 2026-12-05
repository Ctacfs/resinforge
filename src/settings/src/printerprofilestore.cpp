#include "resinforge/settings/printerprofilestore.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>
#include <set>

namespace resinforge::settings {
namespace {

constexpr int kFormat = 1;
const std::set<QString> kKnownKeys{
    QStringLiteral("format"),     QStringLiteral("kind"),        QStringLiteral("name"),
    QStringLiteral("vendor"),     QStringLiteral("model"),       QStringLiteral("notes"),
    QStringLiteral("resolution"), QStringLiteral("screenMm"),    QStringLiteral("buildHeightMm"),
    QStringLiteral("mirror"),     QStringLiteral("orientation"), QStringLiteral("outputFormat")};

QString slug(const QString& name)
{
    QString s = name.toLower();
    s.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    s.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    return s.isEmpty() ? QStringLiteral("printer") : s.left(60);
}

std::string str(const QJsonObject& o, const char* key)
{
    return o.value(QLatin1String(key)).toString().toStdString();
}

} // namespace

PrinterProfileStore::PrinterProfileStore(QString directory) : m_dir(std::move(directory))
{
    reload();
}

QString PrinterProfileStore::defaultDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
           QStringLiteral("/profiles/printers");
}

QString PrinterProfileStore::defaultId()
{
    return QStringLiteral("builtin:anycubic-photon-mono-4k");
}

void PrinterProfileStore::reload()
{
    m_entries.clear();
    m_warnings.clear();
    m_entries.push_back({defaultId(), core::photonMono4K(), true, {}});
    const QDir dir(m_dir);
    const auto files = dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    for (const QFileInfo& fi : files) {
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly)) {
            m_warnings << QStringLiteral("%1: cannot be read").arg(fi.fileName());
            continue;
        }
        core::PrinterProfile p;
        QString error;
        if (!fromJson(f.readAll(), p, &error)) {
            m_warnings << QStringLiteral("%1: %2").arg(fi.fileName(), error);
            continue;
        }
        m_entries.push_back(
            {QStringLiteral("user:") + fi.completeBaseName(), std::move(p), false, fi.absoluteFilePath()});
    }
    sortEntries();
}

void PrinterProfileStore::sortEntries()
{
    std::stable_sort(m_entries.begin(), m_entries.end(), [](const PrinterEntry& a, const PrinterEntry& b) {
        if (a.builtin != b.builtin) {
            return a.builtin;
        }
        return QString::compare(QString::fromStdString(a.profile.name),
                                QString::fromStdString(b.profile.name), Qt::CaseInsensitive) < 0;
    });
}

const PrinterEntry* PrinterProfileStore::find(const QString& id) const
{
    const auto it =
        std::find_if(m_entries.begin(), m_entries.end(), [&](const PrinterEntry& e) { return e.id == id; });
    return it == m_entries.end() ? nullptr : &*it;
}

QString PrinterProfileStore::uniqueName(const QString& base, const QString& exceptId) const
{
    auto taken = [&](const QString& n) {
        return std::any_of(m_entries.begin(), m_entries.end(), [&](const PrinterEntry& e) {
            return e.id != exceptId &&
                   QString::fromStdString(e.profile.name).compare(n, Qt::CaseInsensitive) == 0;
        });
    };
    const QString trimmed = base.trimmed();
    if (!taken(trimmed)) {
        return trimmed;
    }
    for (int i = 2;; ++i) {
        const QString n = QStringLiteral("%1 (%2)").arg(trimmed).arg(i);
        if (!taken(n)) {
            return n;
        }
    }
}

StoreResult PrinterProfileStore::create(core::PrinterProfile profile)
{
    profile.name = uniqueName(QString::fromStdString(profile.name)).toStdString();
    if (!QDir().mkpath(m_dir)) {
        return {{}, QStringLiteral("Cannot create %1").arg(m_dir), {}};
    }
    const QString stem = slug(QString::fromStdString(profile.name));
    QString path = m_dir + QLatin1Char('/') + stem + QStringLiteral(".json");
    for (int i = 2; QFileInfo::exists(path); ++i) {
        path = m_dir + QLatin1Char('/') + stem + QStringLiteral("-%1.json").arg(i);
    }
    StoreResult r = write(path, profile);
    if (!r.ok()) {
        return r;
    }
    r.id = QStringLiteral("user:") + QFileInfo(path).completeBaseName();
    m_entries.push_back({r.id, std::move(profile), false, path});
    sortEntries();
    return r;
}

StoreResult PrinterProfileStore::save(const QString& id, const core::PrinterProfile& profile)
{
    const auto it =
        std::find_if(m_entries.begin(), m_entries.end(), [&](const PrinterEntry& e) { return e.id == id; });
    if (it == m_entries.end()) {
        return {id, QStringLiteral("Unknown profile"), {}};
    }
    if (it->builtin) {
        return {id, QStringLiteral("Built-in profiles are read-only; duplicate it to make changes"), {}};
    }
    core::PrinterProfile p = profile;
    p.name = QString::fromStdString(p.name).trimmed().toStdString();
    if (auto errors = p.validate(); !errors.empty()) {
        return {id, QStringLiteral("Invalid values"), std::move(errors)};
    }
    if (uniqueName(QString::fromStdString(p.name), id) != QString::fromStdString(p.name)) {
        return {id,
                QStringLiteral("Another profile is already named \"%1\"").arg(QString::fromStdString(p.name)),
                {{"name", "is already used by another profile"}}};
    }
    StoreResult r = write(it->filePath, p);
    if (r.ok()) {
        it->profile = std::move(p);
        sortEntries();
    }
    r.id = id;
    return r;
}

StoreResult PrinterProfileStore::remove(const QString& id)
{
    const auto it =
        std::find_if(m_entries.begin(), m_entries.end(), [&](const PrinterEntry& e) { return e.id == id; });
    if (it == m_entries.end() || it->builtin) {
        return {id, QStringLiteral("Only user profiles can be deleted"), {}};
    }
    if (QFile::exists(it->filePath) && !QFile::remove(it->filePath)) {
        return {id, QStringLiteral("Cannot delete %1").arg(it->filePath), {}};
    }
    m_entries.erase(it);
    return {id, {}, {}};
}

StoreResult PrinterProfileStore::write(const QString& path, const core::PrinterProfile& p)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(toJson(p)) < 0 || !f.commit()) {
        return {{}, QStringLiteral("Cannot write %1: %2").arg(path, f.errorString()), {}};
    }
    return {};
}

QByteArray PrinterProfileStore::toJson(const core::PrinterProfile& p)
{
    QJsonObject o;
    for (const auto& [k, v] : p.extra) {
        const QJsonDocument d = QJsonDocument::fromJson("[" + QByteArray::fromStdString(v) + "]");
        if (d.isArray() && !d.array().isEmpty()) {
            o.insert(QString::fromStdString(k), d.array().first());
        }
    }
    o.insert(QStringLiteral("format"), kFormat);
    o.insert(QStringLiteral("kind"), QStringLiteral("printer"));
    o.insert(QStringLiteral("name"), QString::fromStdString(p.name));
    o.insert(QStringLiteral("vendor"), QString::fromStdString(p.vendor));
    o.insert(QStringLiteral("model"), QString::fromStdString(p.model));
    o.insert(QStringLiteral("notes"), QString::fromStdString(p.notes));
    o.insert(QStringLiteral("resolution"), QJsonArray{p.resolutionX, p.resolutionY});
    o.insert(QStringLiteral("screenMm"), QJsonArray{p.screenWidthMm, p.screenDepthMm});
    o.insert(QStringLiteral("buildHeightMm"), p.buildHeightMm);
    o.insert(QStringLiteral("mirror"), QJsonArray{p.mirrorX, p.mirrorY});
    o.insert(QStringLiteral("orientation"), p.orientation == core::ImageOrientation::Portrait
                                                ? QStringLiteral("portrait")
                                                : QStringLiteral("landscape"));
    o.insert(QStringLiteral("outputFormat"), QString::fromStdString(p.outputFormat));
    return QJsonDocument(o).toJson(QJsonDocument::Indented);
}

bool PrinterProfileStore::fromJson(const QByteArray& data, core::PrinterProfile& out, QString* error)
{
    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    auto fail = [&](const QString& e) {
        if (error) {
            *error = e;
        }
        return false;
    };
    if (pe.error != QJsonParseError::NoError) {
        return fail(QStringLiteral("invalid JSON (%1)").arg(pe.errorString()));
    }
    const QJsonObject o = doc.object();
    if (o.value(QStringLiteral("kind")).toString() != QLatin1String("printer")) {
        return fail(QStringLiteral("not a printer profile"));
    }
    core::PrinterProfile p = core::photonMono4K();
    p.name = str(o, "name");
    p.vendor = str(o, "vendor");
    p.model = str(o, "model");
    p.notes = str(o, "notes");
    const QJsonArray res = o.value(QStringLiteral("resolution")).toArray();
    const QJsonArray size = o.value(QStringLiteral("screenMm")).toArray();
    const QJsonArray mirror = o.value(QStringLiteral("mirror")).toArray();
    if (res.size() == 2) {
        p.resolutionX = res[0].toInt();
        p.resolutionY = res[1].toInt();
    }
    if (size.size() == 2) {
        p.screenWidthMm = size[0].toDouble();
        p.screenDepthMm = size[1].toDouble();
    }
    if (o.contains(QStringLiteral("buildHeightMm"))) {
        p.buildHeightMm = o.value(QStringLiteral("buildHeightMm")).toDouble();
    }
    if (mirror.size() == 2) {
        p.mirrorX = mirror[0].toBool();
        p.mirrorY = mirror[1].toBool();
    }
    p.orientation = o.value(QStringLiteral("orientation")).toString() == QLatin1String("portrait")
                        ? core::ImageOrientation::Portrait
                        : core::ImageOrientation::Landscape;
    if (o.contains(QStringLiteral("outputFormat"))) {
        p.outputFormat = str(o, "outputFormat");
    }
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (!kKnownKeys.count(it.key())) {
            const QByteArray v = QJsonDocument(QJsonArray{it.value()}).toJson(QJsonDocument::Compact);
            p.extra[it.key().toStdString()] = v.mid(1, v.size() - 2).toStdString();
        }
    }
    if (const auto errors = p.validate(); !errors.empty()) {
        return fail(QStringLiteral("invalid value: %1 %2")
                        .arg(QString::fromStdString(errors.front().field),
                             QString::fromStdString(errors.front().message)));
    }
    out = std::move(p);
    return true;
}

} // namespace resinforge::settings
