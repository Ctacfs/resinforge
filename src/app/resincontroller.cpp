#include "resincontroller.h"

#include "preferences.h"
#include "printercontroller.h"
#include "resintinker/core/prusa_ini.hpp"

#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

using namespace resintinker;

namespace {
ResinController* s_instance = nullptr;
const QString kCurrentKey = QStringLiteral("resin/current");

QString pendingKey(const QString& id)
{
    // QSettings treats '/' as a group separator; ids contain ':' only.
    return QStringLiteral("resin/pending/") + QString(id).replace(QLatin1Char('/'), QLatin1Char('_'));
}

std::vector<std::string> toStringVector(const QVariant& v)
{
    std::vector<std::string> out;
    for (const QVariant& item : v.toList()) {
        const QString s = item.toString().trimmed();
        if (!s.isEmpty()) {
            out.push_back(s.toStdString());
        }
    }
    return out;
}
} // namespace

ResinController::ResinController(const QString& directory, PrinterController* printers, Preferences* prefs,
                                 QObject* parent)
    : QObject(parent), m_store(directory), m_printers(printers), m_prefs(prefs)
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    for (const QString& w : m_store.warnings()) {
        qWarning("resin profile skipped: %s", qPrintable(w));
    }
    const QString remembered = m_prefs ? m_prefs->loadState(kCurrentKey) : QString();
    m_currentId = m_store.find(remembered) ? remembered : settings::ResinProfileStore::defaultId();
    loadPending();
    recompute();
    if (m_printers) {
        connect(m_printers, &PrinterController::printerChanged, this, &ResinController::profilesChanged);
        connect(m_printers, &PrinterController::profilesChanged, this, &ResinController::profilesChanged);
    }
}

ResinController::~ResinController()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

ResinController* ResinController::instance()
{
    return s_instance;
}

ResinController* ResinController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QVariantList ResinController::profiles() const
{
    struct Row
    {
        const settings::ResinEntry* e;
        bool best;
    };
    std::vector<Row> rows;
    for (const auto& e : m_store.entries()) {
        rows.push_back({&e, m_printers && e.profile.isBestFor(m_printers->current())});
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.best != b.best) {
            return a.best;
        }
        return QString::fromStdString(a.e->profile.name)
                   .compare(QString::fromStdString(b.e->profile.name), Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const Row& r : rows) {
        out << QVariantMap{{QStringLiteral("id"), r.e->id},
                           {QStringLiteral("name"), QString::fromStdString(r.e->profile.name)},
                           {QStringLiteral("builtin"), r.e->builtin},
                           {QStringLiteral("bestFor"), r.best}};
    }
    return out;
}

QString ResinController::currentName() const
{
    const auto* e = m_store.find(m_currentId);
    return e ? QString::fromStdString(e->profile.name) : QString();
}

bool ResinController::currentBuiltin() const
{
    const auto* e = m_store.find(m_currentId);
    return e && e->builtin;
}

bool ResinController::tunedForPrinter() const
{
    return !m_printers || m_effective.isBestFor(m_printers->current());
}

QVariant ResinController::read(const core::ResinProfile& p, const QString& key)
{
    if (const auto* f = core::findResinNumberField(key.toStdString())) {
        return f->integer ? QVariant(int(f->get(p))) : QVariant(f->get(p));
    }
    if (key == QLatin1String("bestFor")) {
        QStringList l;
        for (const auto& b : p.bestFor) {
            l << QString::fromStdString(b);
        }
        return l;
    }
    const std::string* s = key == QLatin1String("name")           ? &p.name
                           : key == QLatin1String("vendor")       ? &p.vendor
                           : key == QLatin1String("materialType") ? &p.materialType
                           : key == QLatin1String("colour")       ? &p.colour
                           : key == QLatin1String("notes")        ? &p.notes
                                                                  : nullptr;
    return s ? QVariant(QString::fromStdString(*s)) : QVariant();
}

bool ResinController::apply(core::ResinProfile& p, const QString& key, const QVariant& value)
{
    if (const auto* f = core::findResinNumberField(key.toStdString())) {
        bool ok = false;
        const double v = value.toString().trimmed().replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
        if (!ok || !std::isfinite(v)) {
            return false;
        }
        if (f->integer && v != std::floor(v)) {
            return false;
        }
        f->set(p, v);
        return true;
    }
    if (key == QLatin1String("bestFor")) {
        p.bestFor = toStringVector(value);
        return true;
    }
    std::string* s = key == QLatin1String("vendor")         ? &p.vendor
                     : key == QLatin1String("materialType") ? &p.materialType
                     : key == QLatin1String("colour")       ? &p.colour
                     : key == QLatin1String("notes")        ? &p.notes
                                                            : nullptr;
    if (!s) {
        return false; // unknown key, or the name (changed through Save as)
    }
    *s = value.toString().toStdString();
    return true;
}

QVariantMap ResinController::values() const
{
    QVariantMap out;
    for (const auto& f : core::resinNumberFields()) {
        out.insert(QString::fromLatin1(f.key), read(m_effective, QString::fromLatin1(f.key)));
    }
    for (const char* k : {"name", "vendor", "materialType", "colour", "notes", "bestFor"}) {
        out.insert(QLatin1String(k), read(m_effective, QLatin1String(k)));
    }
    return out;
}

void ResinController::recompute()
{
    const auto* e = m_store.find(m_currentId);
    core::ResinProfile p = e ? e->profile : core::genericMono4KResin();
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        core::ResinProfile candidate = p;
        if (apply(candidate, it.key(), it.value())) {
            p = candidate;
            ++it;
        } else {
            it = m_pending.erase(it); // stale entry (e.g. a field that no longer exists)
        }
    }
    // Drop pending values equal to the stored ones (e.g. edited back by hand).
    if (e) {
        for (auto it = m_pending.begin(); it != m_pending.end();) {
            if (read(e->profile, it.key()) == read(p, it.key())) {
                it = m_pending.erase(it);
            } else {
                ++it;
            }
        }
    }
    m_effective = p;
}

void ResinController::loadPending()
{
    m_pending.clear();
    if (!m_prefs) {
        return;
    }
    const QString json = m_prefs->loadState(pendingKey(m_currentId));
    if (!json.isEmpty()) {
        m_pending = QJsonDocument::fromJson(json.toUtf8()).object().toVariantMap();
    }
}

void ResinController::storePending() const
{
    if (!m_prefs) {
        return;
    }
    const QString json =
        m_pending.isEmpty()
            ? QString()
            : QString::fromUtf8(
                  QJsonDocument(QJsonObject::fromVariantMap(m_pending)).toJson(QJsonDocument::Compact));
    m_prefs->saveState(pendingKey(m_currentId), json);
}

void ResinController::setCurrent(const QString& id)
{
    if (!m_store.find(id)) {
        return;
    }
    m_currentId = id;
    if (m_prefs) {
        m_prefs->saveState(kCurrentKey, id);
    }
    m_fieldErrors.clear();
    loadPending();
    recompute();
    emit currentChanged();
    emit valuesChanged();
    emit profilesChanged(); // tuned-for-printer flag
}

void ResinController::select(const QString& id)
{
    if (id != m_currentId) {
        setCurrent(id);
    }
}

bool ResinController::setField(const QString& key, const QVariant& value)
{
    core::ResinProfile candidate = m_effective;
    QString error;
    if (!apply(candidate, key, value)) {
        error = QStringLiteral("not a valid value");
    } else {
        for (const auto& e : candidate.validate()) {
            if (QString::fromStdString(e.field) == key) {
                error = QString::fromStdString(e.message);
            }
        }
    }
    if (!error.isEmpty()) {
        m_fieldErrors.insert(key, error);
        emit valuesChanged();
        return false;
    }
    m_fieldErrors.remove(key);
    m_pending.insert(key, read(candidate, key));
    recompute();
    storePending();
    emit valuesChanged();
    if (key == QLatin1String("bestFor")) {
        emit profilesChanged();
    }
    return true;
}

void ResinController::resetField(const QString& key)
{
    m_fieldErrors.remove(key);
    m_pending.remove(key);
    recompute();
    storePending();
    emit valuesChanged();
    emit profilesChanged();
}

void ResinController::reset()
{
    m_fieldErrors.clear();
    m_pending.clear();
    recompute();
    storePending();
    emit valuesChanged();
    emit profilesChanged();
}

QVariantMap ResinController::result(const settings::StoreResult& r) const
{
    QVariantMap fieldErrors;
    QStringList parts;
    for (const auto& e : r.fieldErrors) {
        fieldErrors.insert(QString::fromStdString(e.field), QString::fromStdString(e.message));
        parts << QString::fromStdString(e.field) + QLatin1Char(' ') + QString::fromStdString(e.message);
    }
    return {{QStringLiteral("ok"), r.ok()},
            {QStringLiteral("id"), r.id},
            {QStringLiteral("error"), parts.isEmpty() ? r.error : parts.join(QStringLiteral("; "))},
            {QStringLiteral("fieldErrors"), fieldErrors}};
}

QVariantMap ResinController::save()
{
    const auto r = m_store.save(m_currentId, m_effective);
    if (r.ok()) {
        m_pending.clear();
        storePending();
        recompute();
        emit profilesChanged();
        emit currentChanged();
        emit valuesChanged();
    }
    return result(r);
}

QVariantMap ResinController::saveAs(const QString& name)
{
    core::ResinProfile p = m_effective;
    p.name = name.trimmed().toStdString();
    if (const auto errors = p.validate(); !errors.empty()) {
        return result({{}, QStringLiteral("Invalid values"), errors});
    }
    const QString previous = m_currentId;
    const auto r = m_store.create(p);
    if (r.ok()) {
        // The edits now live in the new profile; the original one is back to its stored values.
        m_pending.clear();
        storePending();
        emit profilesChanged();
        setCurrent(r.id);
        Q_UNUSED(previous);
    }
    return result(r);
}

QVariantMap ResinController::remove(const QString& id)
{
    const auto r = m_store.remove(id);
    if (r.ok()) {
        if (m_prefs) {
            m_prefs->saveState(pendingKey(id), {});
        }
        emit profilesChanged();
        if (id == m_currentId) {
            m_pending.clear();
            setCurrent(settings::ResinProfileStore::defaultId());
        }
    }
    return result(r);
}

void ResinController::reload()
{
    m_store.reload();
    if (!m_store.find(m_currentId)) {
        setCurrent(settings::ResinProfileStore::defaultId());
    } else {
        recompute();
        emit valuesChanged();
    }
    emit profilesChanged();
}

QString ResinController::fileOf(const QString& id) const
{
    const auto* e = m_store.find(id);
    return e ? e->filePath : QString();
}

QVariantMap ResinController::importPrusa(const QUrl& file)
{
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), QStringLiteral("Cannot read %1").arg(path)}};
    }
    const QByteArray data = f.readAll();
    const auto imported =
        core::importPrusaResins(std::string_view(data.constData(), std::size_t(data.size())),
                                QFileInfo(path).completeBaseName().toStdString());
    if (!imported.error.empty()) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), QString::fromStdString(imported.error)}};
    }
    QStringList ids, lines;
    for (const auto& imp : imported.resins) {
        const auto r = m_store.create(imp.profile);
        if (!r.ok()) {
            lines << r.error;
            continue;
        }
        ids << r.id;
        QString line =
            QStringLiteral("%1: imported").arg(QString::fromStdString(m_store.find(r.id)->profile.name));
        if (!imp.defaulted.empty()) {
            QStringList d;
            for (const auto& k : imp.defaulted) {
                d << QString::fromStdString(k);
            }
            line += QStringLiteral("; defaults used for %1").arg(d.join(QStringLiteral(", ")));
        }
        if (!imp.ignoredKeys.empty()) {
            line += QStringLiteral("; %1 PrusaSlicer keys ignored").arg(imp.ignoredKeys.size());
        }
        lines << line;
    }
    emit profilesChanged();
    return {{QStringLiteral("ok"), !ids.isEmpty()},
            {QStringLiteral("ids"), ids},
            {QStringLiteral("error"), ids.isEmpty() ? lines.join(QLatin1Char('\n')) : QString()},
            {QStringLiteral("report"), lines.join(QLatin1Char('\n'))}};
}

QVariantMap ResinController::exportPrusa(const QUrl& file) const
{
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    QSaveFile f(path);
    const std::string ini = core::exportPrusaResin(m_effective);
    if (!f.open(QIODevice::WriteOnly) || f.write(ini.data(), qint64(ini.size())) < 0 || !f.commit()) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), QStringLiteral("Cannot write %1: %2").arg(path, f.errorString())}};
    }
    return {{QStringLiteral("ok"), true}};
}

const core::ResinProfile& ResinController::stored() const
{
    if (const auto* e = m_store.find(m_currentId)) {
        return e->profile;
    }
    return m_effective;
}
