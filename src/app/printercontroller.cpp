#include "printercontroller.h"

#include "resintinker/core/formats/registry.hpp"

#include "resintinker/core/prusa_ini.hpp"
#include "resintinker/core/resin.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJSEngine>
#include <QQmlEngine>
#include <QSaveFile>
#include <algorithm>

using namespace resintinker;

namespace {
PrinterController* s_instance = nullptr;

QString fieldLabel(const std::string& field)
{
    static const QHash<QString, QString> labels{
        {QStringLiteral("resolutionX"), QStringLiteral("resolution X")},
        {QStringLiteral("resolutionY"), QStringLiteral("resolution Y")},
        {QStringLiteral("screenWidthMm"), QStringLiteral("screen width")},
        {QStringLiteral("screenDepthMm"), QStringLiteral("screen depth")},
        {QStringLiteral("buildHeightMm"), QStringLiteral("build height")},
        {QStringLiteral("outputFormat"), QStringLiteral("output format")},
        {QStringLiteral("formatVersion"), QStringLiteral("file version")}};
    const QString f = QString::fromStdString(field);
    return labels.value(f, f);
}
} // namespace

PrinterController::PrinterController(const QString& directory, const QString& rememberedId, PersistFn persist,
                                     QObject* parent)
    : QObject(parent), m_store(directory), m_persist(std::move(persist))
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    for (const QString& w : m_store.warnings()) {
        qWarning("printer profile skipped: %s", qPrintable(w));
    }
    if (!rememberedId.isEmpty() && !m_store.find(rememberedId)) {
        qWarning("remembered printer %s not found, using the default", qPrintable(rememberedId));
    }
    setCurrent(m_store.find(rememberedId) ? rememberedId : settings::PrinterProfileStore::defaultId(), false);
}

PrinterController::~PrinterController()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

PrinterController* PrinterController::instance()
{
    return s_instance;
}

PrinterController* PrinterController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

const core::PrinterProfile& PrinterController::current() const
{
    return m_current;
}

QStringList PrinterController::outputFormats() const
{
    QStringList out;
    for (const auto& f : core::knownOutputFormats()) {
        out << QString::fromStdString(f);
    }
    return out;
}

QVariantList PrinterController::formatInfos() const
{
    QVariantList out;
    for (const core::formats::FormatInfo& f : core::formats::outputFormats()) {
        QVariantList versions;
        for (const std::uint32_t v : f.versions) {
            versions << int(v);
        }
        out << QVariantMap{{QStringLiteral("id"), QString::fromStdString(f.id)},
                           {QStringLiteral("label"), QStringLiteral("%1 — %2").arg(QString::fromStdString(f.id),
                                                                                  QString::fromStdString(f.printers))},
                           {QStringLiteral("versions"), versions},
                           {QStringLiteral("defaultVersion"), int(f.defaultVersion)},
                           {QStringLiteral("experimental"), f.experimental}};
    }
    return out;
}

bool PrinterController::isExperimental(const QString& id)
{
    for (const core::BuiltinPrinter& b : core::builtinPrinters()) {
        if (QString::fromStdString(b.id) == id) {
            return b.experimental;
        }
    }
    return false;
}

QVariantList PrinterController::profiles() const
{
    QVariantList out;
    for (const auto& e : m_store.entries()) {
        out << QVariantMap{{QStringLiteral("id"), e.id},
                           {QStringLiteral("name"), QString::fromStdString(e.profile.name)},
                           {QStringLiteral("vendor"), QString::fromStdString(e.profile.vendor)},
                           {QStringLiteral("model"), QString::fromStdString(e.profile.model)},
                           {QStringLiteral("builtin"), e.builtin},
                           {QStringLiteral("experimental"), e.builtin && isExperimental(e.id)}};
    }
    return out;
}

void PrinterController::setCurrent(const QString& id, bool persist)
{
    const auto* e = m_store.find(id);
    if (!e) {
        return;
    }
    const bool idChanged = id != m_currentId;
    const bool profileChanged = !(e->profile == m_current);
    m_currentId = id;
    m_current = e->profile;
    if (persist && m_persist && idChanged) {
        m_persist(id);
    }
    if (idChanged || profileChanged) {
        emit currentChanged();
        emit printerChanged();
    }
}

void PrinterController::select(const QString& id)
{
    setCurrent(id, true);
}

namespace {
QVariantMap toVariantMap(const std::map<std::string, std::string>& m)
{
    QVariantMap out;
    for (const auto& [k, v] : m) {
        out.insert(QString::fromStdString(k), QString::fromStdString(v));
    }
    return out;
}

// Labels of the resin options, with their Slice panel section.
QString resinOptionLabel(const QString& key)
{
    static const QHash<QString, const char*> labels{
        {QStringLiteral("layerHeightMm"), QT_TRANSLATE_NOOP("PrinterController", "Layer height")},
        {QStringLiteral("antiAliasing"), QT_TRANSLATE_NOOP("PrinterController", "Anti-aliasing")},
        {QStringLiteral("transitionLayers"), QT_TRANSLATE_NOOP("PrinterController", "Transition layers")},
        {QStringLiteral("bottomLayers"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Count")},
        {QStringLiteral("bottomExposureS"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Exposure")},
        {QStringLiteral("bottomLightOffS"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Light-off delay")},
        {QStringLiteral("bottomLiftHeightMm"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Lift height")},
        {QStringLiteral("bottomLiftSpeedMmS"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Lift speed")},
        {QStringLiteral("bottomLift2HeightMm"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Lift height 2")},
        {QStringLiteral("bottomLift2SpeedMmS"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Lift speed 2")},
        {QStringLiteral("bottomRetractSpeedMmS"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Retract speed")},
        {QStringLiteral("bottomRetract2HeightMm"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Retract height 2")},
        {QStringLiteral("bottomRetract2SpeedMmS"), QT_TRANSLATE_NOOP("PrinterController", "Bottom layers › Retract speed 2")},
        {QStringLiteral("normalExposureS"), QT_TRANSLATE_NOOP("PrinterController", "Normal layers › Exposure")},
        {QStringLiteral("normalLightOffS"), QT_TRANSLATE_NOOP("PrinterController", "Normal layers › Light-off delay")},
        {QStringLiteral("normalLiftHeightMm"), QT_TRANSLATE_NOOP("PrinterController", "Normal layers › Lift height")},
        {QStringLiteral("normalLiftSpeedMmS"), QT_TRANSLATE_NOOP("PrinterController", "Normal layers › Lift speed")},
        {QStringLiteral("normalLift2HeightMm"), QT_TRANSLATE_NOOP("PrinterController", "Normal layers › Lift height 2")},
        {QStringLiteral("normalLift2SpeedMmS"), QT_TRANSLATE_NOOP("PrinterController", "Normal layers › Lift speed 2")},
        {QStringLiteral("retractSpeedMmS"), QT_TRANSLATE_NOOP("PrinterController", "Normal layers › Retract speed")},
        {QStringLiteral("normalRetract2HeightMm"), QT_TRANSLATE_NOOP("PrinterController", "Normal layers › Retract height 2")},
        {QStringLiteral("retract2SpeedMmS"), QT_TRANSLATE_NOOP("PrinterController", "Normal layers › Retract speed 2")},
        {QStringLiteral("xyCompensationMm"), QT_TRANSLATE_NOOP("PrinterController", "XY compensation")},
        {QStringLiteral("elephantFootMm"), QT_TRANSLATE_NOOP("PrinterController", "Elephant foot")}};
    const auto it = labels.constFind(key);
    return it == labels.constEnd() ? key : QCoreApplication::translate("PrinterController", it.value());
}
} // namespace

QStringList PrinterController::unsupported() const
{
    QStringList out;
    for (const auto& [k, v] : core::formats::effectivePrinter(current()).unsupportedResinFields) {
        out.append(QString::fromStdString(k));
    }
    return out;
}

QVariantList PrinterController::resinOptions() const
{
    QVariantList out;
    for (const auto& f : core::resinNumberFields()) {
        const QString key = QString::fromLatin1(f.key);
        const char* suggested = core::suggestedResinReplacement(f.key);
        out.append(QVariantMap{{QStringLiteral("key"), key},
                               {QStringLiteral("label"), resinOptionLabel(key)},
                               {QStringLiteral("suggested"), suggested ? QString::fromLatin1(suggested) : QString()}});
    }
    return out;
}

QString PrinterController::unsupportedHint(const QString& key) const
{
    const core::PrinterProfile& p = current();
    const std::string k = key.toStdString();
    QString hint;
    std::string replacement;
    if (const auto it = p.unsupportedResinFields.find(k); it != p.unsupportedResinFields.end()) {
        hint = tr("%1 does not support this option.").arg(QString::fromStdString(p.name));
        replacement = it->second;
    } else {
        const auto limits = core::formats::formatUnsupported(p);
        const auto lt = limits.find(k);
        const core::formats::FormatInfo* f = core::formats::findFormat(p.outputFormat);
        if (lt == limits.end() || !f) {
            return {};
        }
        hint = tr("%1 v%2 files cannot store this.")
                   .arg(QString::fromStdString(f->displayName.empty() ? f->id : f->displayName))
                   .arg(core::formats::versionFor(*f, p));
        replacement = lt->second;
    }
    if (replacement == core::formats::kForcedZero) {
        hint += QLatin1Char(' ') + tr("It is not used.");
    } else if (!replacement.empty()) {
        hint += QLatin1Char(' ') + tr("It uses “%1” instead.").arg(resinOptionLabel(QString::fromStdString(replacement)));
    }
    return hint;
}

QVariantMap PrinterController::toMap(const settings::PrinterEntry& e)
{
    const core::PrinterProfile& p = e.profile;
    return {{QStringLiteral("id"), e.id},
            {QStringLiteral("builtin"), e.builtin},
            {QStringLiteral("name"), QString::fromStdString(p.name)},
            {QStringLiteral("vendor"), QString::fromStdString(p.vendor)},
            {QStringLiteral("model"), QString::fromStdString(p.model)},
            {QStringLiteral("notes"), QString::fromStdString(p.notes)},
            {QStringLiteral("resolutionX"), p.resolutionX},
            {QStringLiteral("resolutionY"), p.resolutionY},
            {QStringLiteral("screenWidthMm"), p.screenWidthMm},
            {QStringLiteral("screenDepthMm"), p.screenDepthMm},
            {QStringLiteral("buildHeightMm"), p.buildHeightMm},
            {QStringLiteral("mirrorX"), p.mirrorX},
            {QStringLiteral("mirrorY"), p.mirrorY},
            {QStringLiteral("portrait"), p.orientation == core::ImageOrientation::Portrait},
            {QStringLiteral("outputFormat"), QString::fromStdString(p.outputFormat)},
            {QStringLiteral("formatVersion"), int(p.formatVersion)},
            {QStringLiteral("experimental"), e.builtin && isExperimental(e.id)},
            {QStringLiteral("unsupported"), toVariantMap(p.unsupportedResinFields)}};
}

core::PrinterProfile PrinterController::fromMap(const QVariantMap& m, core::PrinterProfile p)
{
    auto str = [&](const char* k, std::string& f) {
        if (m.contains(QLatin1String(k))) {
            f = m.value(QLatin1String(k)).toString().toStdString();
        }
    };
    auto num = [&](const char* k, double& f) {
        if (m.contains(QLatin1String(k))) {
            bool ok = false;
            const double v = m.value(QLatin1String(k))
                                 .toString()
                                 .replace(QLatin1Char(','), QLatin1Char('.'))
                                 .toDouble(&ok);
            f = ok ? v : 0.0; // 0 fails validation with a message
        }
    };
    auto integer = [&](const char* k, int& f) {
        double v = f;
        num(k, v);
        f = (v == static_cast<int>(v)) ? static_cast<int>(v) : 0;
    };
    auto flag = [&](const char* k, bool& f) {
        if (m.contains(QLatin1String(k))) {
            f = m.value(QLatin1String(k)).toBool();
        }
    };
    str("name", p.name);
    str("vendor", p.vendor);
    str("model", p.model);
    str("notes", p.notes);
    str("outputFormat", p.outputFormat);
    if (m.contains(QStringLiteral("formatVersion"))) {
        p.formatVersion = std::uint32_t(std::max(0, m.value(QStringLiteral("formatVersion")).toInt()));
    }
    if (m.contains(QStringLiteral("unsupported"))) {
        p.unsupportedResinFields.clear(); // option → replacement ("" = none)
        const QVariantMap un = m.value(QStringLiteral("unsupported")).toMap();
        for (auto it = un.begin(); it != un.end(); ++it) {
            p.unsupportedResinFields[it.key().toStdString()] = it.value().toString().toStdString();
        }
    }
    integer("resolutionX", p.resolutionX);
    integer("resolutionY", p.resolutionY);
    num("screenWidthMm", p.screenWidthMm);
    num("screenDepthMm", p.screenDepthMm);
    num("buildHeightMm", p.buildHeightMm);
    flag("mirrorX", p.mirrorX);
    flag("mirrorY", p.mirrorY);
    if (m.contains(QStringLiteral("portrait"))) {
        p.orientation = m.value(QStringLiteral("portrait")).toBool() ? core::ImageOrientation::Portrait
                                                                     : core::ImageOrientation::Landscape;
    }
    return p;
}

QVariantMap PrinterController::result(const settings::StoreResult& r)
{
    QVariantMap fieldErrors;
    for (const auto& e : r.fieldErrors) {
        fieldErrors.insert(QString::fromStdString(e.field), QString::fromStdString(e.message));
    }
    QString error = r.error;
    if (!r.fieldErrors.empty()) {
        QStringList parts;
        for (const auto& e : r.fieldErrors) {
            parts << fieldLabel(e.field) + QStringLiteral(" ") + QString::fromStdString(e.message);
        }
        error = parts.join(QStringLiteral("; "));
    }
    return {{QStringLiteral("ok"), r.ok()},
            {QStringLiteral("id"), r.id},
            {QStringLiteral("error"), error},
            {QStringLiteral("fieldErrors"), fieldErrors}};
}

QVariantMap PrinterController::profile(const QString& id) const
{
    const auto* e = m_store.find(id);
    return e ? toMap(*e) : QVariantMap{};
}

QVariantMap PrinterController::save(const QString& id, const QVariantMap& fields)
{
    const auto* e = m_store.find(id);
    if (!e) {
        return result({id, QStringLiteral("Unknown profile"), {}});
    }
    const auto r = m_store.save(id, fromMap(fields, e->profile));
    if (r.ok()) {
        emit profilesChanged();
        if (id == m_currentId) {
            setCurrent(id, false);
        }
    }
    return result(r);
}

QVariantMap PrinterController::duplicate(const QString& id)
{
    const auto* e = m_store.find(id);
    if (!e) {
        return result({id, QStringLiteral("Unknown profile"), {}});
    }
    const auto r = m_store.create(e->profile);
    if (r.ok()) {
        emit profilesChanged();
    }
    return result(r);
}

QString PrinterController::importProfile(const core::PrinterProfile& profile)
{
    const auto r = m_store.create(profile);
    if (!r.ok()) {
        return {};
    }
    emit profilesChanged();
    return r.id;
}

QVariantMap PrinterController::createNew()
{
    core::PrinterProfile p = core::photonMono4K();
    p.name = "New printer";
    p.vendor.clear();
    p.model.clear();
    const auto r = m_store.create(p);
    if (r.ok()) {
        emit profilesChanged();
    }
    return result(r);
}

QVariantMap PrinterController::remove(const QString& id)
{
    const auto r = m_store.remove(id);
    if (r.ok()) {
        emit profilesChanged();
        if (id == m_currentId) {
            setCurrent(settings::PrinterProfileStore::defaultId(), true);
        }
    }
    return result(r);
}

void PrinterController::reload()
{
    m_store.reload();
    emit profilesChanged();
    setCurrent(m_store.find(m_currentId) ? m_currentId : settings::PrinterProfileStore::defaultId(), true);
}

QVariantMap PrinterController::importPrusa(const QUrl& file)
{
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), QStringLiteral("Cannot read %1").arg(path)}};
    }
    const QByteArray data = f.readAll();
    const auto imported =
        core::importPrusaPrinters(std::string_view(data.constData(), std::size_t(data.size())),
                                  QFileInfo(path).completeBaseName().toStdString());
    if (!imported.error.empty()) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), QString::fromStdString(imported.error)}};
    }
    QStringList ids, lines;
    for (const auto& imp : imported.printers) {
        const auto r = m_store.create(imp.profile);
        if (!r.ok()) {
            lines << r.error;
            continue;
        }
        ids << r.id;
        const QString name = QString::fromStdString(m_store.find(r.id)->profile.name);
        QString line = QStringLiteral("%1: imported").arg(name);
        if (!imp.defaulted.empty()) {
            QStringList d;
            for (const auto& field : imp.defaulted) {
                d << fieldLabel(field);
            }
            line += QStringLiteral("; defaults used for %1").arg(d.join(QStringLiteral(", ")));
        }
        if (!imp.ignoredKeys.empty()) {
            QStringList k;
            for (std::size_t i = 0; i < imp.ignoredKeys.size() && i < 6; ++i) {
                k << QString::fromStdString(imp.ignoredKeys[i]);
            }
            line += QStringLiteral("; %1 PrusaSlicer keys ignored (%2%3)")
                        .arg(imp.ignoredKeys.size())
                        .arg(k.join(QStringLiteral(", ")),
                             imp.ignoredKeys.size() > 6 ? QStringLiteral(", …") : QString());
        }
        lines << line;
    }
    emit profilesChanged();
    return {{QStringLiteral("ok"), !ids.isEmpty()},
            {QStringLiteral("ids"), ids},
            {QStringLiteral("error"), ids.isEmpty() ? lines.join(QLatin1Char('\n')) : QString()},
            {QStringLiteral("report"), lines.join(QLatin1Char('\n'))}};
}

QVariantMap PrinterController::exportPrusa(const QString& id, const QUrl& file) const
{
    const auto* e = m_store.find(id);
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    if (!e) {
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("Unknown profile")}};
    }
    QSaveFile f(path);
    const std::string ini = core::exportPrusaPrinter(e->profile);
    if (!f.open(QIODevice::WriteOnly) || f.write(ini.data(), qint64(ini.size())) < 0 || !f.commit()) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), QStringLiteral("Cannot write %1: %2").arg(path, f.errorString())}};
    }
    return {{QStringLiteral("ok"), true}};
}
