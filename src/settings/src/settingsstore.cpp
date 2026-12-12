#include "resintinker/settings/settingsstore.hpp"

#include <QSettings>
#include <array>

namespace resintinker::settings {
namespace {

constexpr std::array<const char*, core::kAxisCount> kAxisKeys = {"tx", "ty", "tz", "rx", "ry", "rz"};

float readFloat(const QSettings& s, const QString& key, float fallback)
{
    if (!s.contains(key)) {
        return fallback;
    }
    bool ok = false;
    const double v = s.value(key).toString().toDouble(&ok);
    return ok ? static_cast<float>(v) : fallback;
}

bool readBool(const QSettings& s, const QString& key, bool fallback)
{
    if (!s.contains(key)) {
        return fallback;
    }
    const QString v = s.value(key).toString().trimmed().toLower();
    if (v == QLatin1String("true") || v == QLatin1String("1")) {
        return true;
    }
    if (v == QLatin1String("false") || v == QLatin1String("0")) {
        return false;
    }
    return fallback;
}

QString readString(const QSettings& s, const QString& key)
{
    return s.value(key).toString().trimmed().toLower();
}

} // namespace

SettingsStore::SettingsStore()
    : m_settings(std::make_unique<QSettings>(QSettings::NativeFormat, QSettings::UserScope,
                                             QStringLiteral("ResinTinker"), QStringLiteral("ResinTinker")))
{
}

SettingsStore::SettingsStore(const QString& iniFile)
    : m_settings(std::make_unique<QSettings>(iniFile, QSettings::IniFormat))
{
}

SettingsStore::~SettingsStore()
{
    m_settings->sync();
}

core::SpaceMouseSettings SettingsStore::loadSpaceMouse() const
{
    const QSettings& s = *m_settings;
    core::SpaceMouseSettings r;
    const QString mode = readString(s, QStringLiteral("spacemouse/mode"));
    if (mode == QLatin1String("camera")) {
        r.mode = core::SpaceMouseMode::Camera;
    } // "object" or anything unknown -> default (object)
    r.roll = readBool(s, QStringLiteral("spacemouse/roll"), r.roll);
    for (std::size_t i = 0; i < core::kAxisCount; ++i) {
        r.invert[i] = readBool(s, QStringLiteral("spacemouse/invert/") + QLatin1String(kAxisKeys[i]), false);
    }
    r.sensitivity = readFloat(s, QStringLiteral("spacemouse/sensitivity"), r.sensitivity);
    r.translationSpeed = readFloat(s, QStringLiteral("spacemouse/translationSpeed"), r.translationSpeed);
    r.rotationSpeed = readFloat(s, QStringLiteral("spacemouse/rotationSpeed"), r.rotationSpeed);
    r.deadZone = readFloat(s, QStringLiteral("spacemouse/deadZone"), r.deadZone);
    r.clamp();
    return r;
}

core::MouseSettings SettingsStore::loadMouse() const
{
    const QSettings& s = *m_settings;
    core::MouseSettings r;
    if (readString(s, QStringLiteral("mouse/orbitButton")) == QLatin1String("middle")) {
        r.orbitButton = core::OrbitButton::Middle;
    }
    r.invertWheel = readBool(s, QStringLiteral("mouse/invertWheel"), r.invertWheel);
    r.zoomToCursor = readBool(s, QStringLiteral("mouse/zoomToCursor"), r.zoomToCursor);
    r.orbitSpeed = readFloat(s, QStringLiteral("mouse/orbitSpeed"), r.orbitSpeed);
    r.clamp();
    return r;
}

core::NavigationSettings SettingsStore::loadNavigation() const
{
    const QSettings& s = *m_settings;
    core::NavigationSettings r;
    r.doubleClickPivot = readBool(s, QStringLiteral("navigation/doubleClickPivot"), r.doubleClickPivot);
    r.showPivot = readBool(s, QStringLiteral("navigation/showPivot"), r.showPivot);
    r.closeRangeMm = readFloat(s, QStringLiteral("navigation/closeRangeMm"), r.closeRangeMm);
    r.clamp();
    return r;
}

void SettingsStore::save(const core::NavigationSettings& in)
{
    core::NavigationSettings v = in;
    v.clamp();
    QSettings& s = *m_settings;
    s.setValue(QStringLiteral("navigation/doubleClickPivot"), v.doubleClickPivot);
    s.setValue(QStringLiteral("navigation/showPivot"), v.showPivot);
    s.setValue(QStringLiteral("navigation/closeRangeMm"), static_cast<double>(v.closeRangeMm));
    writeSchemaVersion();
}

void SettingsStore::save(const core::SpaceMouseSettings& in)
{
    core::SpaceMouseSettings v = in;
    v.clamp();
    QSettings& s = *m_settings;
    s.setValue(QStringLiteral("spacemouse/mode"),
               v.mode == core::SpaceMouseMode::Camera ? QStringLiteral("camera") : QStringLiteral("object"));
    s.setValue(QStringLiteral("spacemouse/roll"), v.roll);
    for (std::size_t i = 0; i < core::kAxisCount; ++i) {
        s.setValue(QStringLiteral("spacemouse/invert/") + QLatin1String(kAxisKeys[i]), v.invert[i]);
    }
    s.setValue(QStringLiteral("spacemouse/sensitivity"), static_cast<double>(v.sensitivity));
    s.setValue(QStringLiteral("spacemouse/translationSpeed"), static_cast<double>(v.translationSpeed));
    s.setValue(QStringLiteral("spacemouse/rotationSpeed"), static_cast<double>(v.rotationSpeed));
    s.setValue(QStringLiteral("spacemouse/deadZone"), static_cast<double>(v.deadZone));
    writeSchemaVersion();
}

void SettingsStore::save(const core::MouseSettings& in)
{
    core::MouseSettings v = in;
    v.clamp();
    QSettings& s = *m_settings;
    s.setValue(QStringLiteral("mouse/orbitButton"), v.orbitButton == core::OrbitButton::Middle
                                                        ? QStringLiteral("middle")
                                                        : QStringLiteral("left"));
    s.setValue(QStringLiteral("mouse/invertWheel"), v.invertWheel);
    s.setValue(QStringLiteral("mouse/zoomToCursor"), v.zoomToCursor);
    s.setValue(QStringLiteral("mouse/orbitSpeed"), static_cast<double>(v.orbitSpeed));
    writeSchemaVersion();
}

QString SettingsStore::loadCurrentPrinter() const
{
    return m_settings->value(QStringLiteral("printer/current")).toString().trimmed();
}

void SettingsStore::saveCurrentPrinter(const QString& id)
{
    m_settings->setValue(QStringLiteral("printer/current"), id);
}

QString SettingsStore::loadUvtoolsPath() const
{
    return m_settings->value(QStringLiteral("tools/uvtoolsPath")).toString().trimmed();
}

void SettingsStore::saveUvtoolsPath(const QString& path)
{
    const QString p = path.trimmed();
    if (p.isEmpty()) {
        m_settings->remove(QStringLiteral("tools/uvtoolsPath"));
    } else {
        m_settings->setValue(QStringLiteral("tools/uvtoolsPath"), p);
    }
}

QString SettingsStore::loadState(const QString& key) const
{
    return m_settings->value(QStringLiteral("state/") + key).toString();
}

void SettingsStore::saveState(const QString& key, const QString& value)
{
    if (value.isEmpty()) {
        m_settings->remove(QStringLiteral("state/") + key);
    } else {
        m_settings->setValue(QStringLiteral("state/") + key, value);
    }
}

core::ModelSettings SettingsStore::loadModels() const
{
    core::ModelSettings r;
    const QString unit = readString(*m_settings, QStringLiteral("import/defaultUnit"));
    if (unit == QLatin1String("cm")) {
        r.defaultUnit = core::ModelUnit::Centimeter;
    } else if (unit == QLatin1String("inch")) {
        r.defaultUnit = core::ModelUnit::Inch;
    } // "mm" or anything unknown -> millimeters
    r.arrangeSpacing =
        readFloat(*m_settings, QStringLiteral("models/arrangeSpacing"), static_cast<float>(r.arrangeSpacing));
    r.clamp();
    return r;
}

core::UnitSettings SettingsStore::loadUnits() const
{
    core::UnitSettings r; // unknown values -> defaults (mm, mm/s)
    if (readString(*m_settings, QStringLiteral("units/length")) == QLatin1String("inch")) {
        r.length = core::LengthUnit::Inch;
    }
    if (readString(*m_settings, QStringLiteral("units/speed")) == QLatin1String("mm/min")) {
        r.speed = core::SpeedUnit::MmPerMinute;
    }
    return r;
}

void SettingsStore::save(const core::UnitSettings& v)
{
    m_settings->setValue(QStringLiteral("units/length"),
                         v.length == core::LengthUnit::Inch ? QStringLiteral("inch") : QStringLiteral("mm"));
    m_settings->setValue(QStringLiteral("units/speed"), v.speed == core::SpeedUnit::MmPerMinute
                                                            ? QStringLiteral("mm/min")
                                                            : QStringLiteral("mm/s"));
    writeSchemaVersion();
}

core::ProjectSettings SettingsStore::loadProject() const
{
    core::ProjectSettings r;
    r.autosave = readBool(*m_settings, QStringLiteral("project/autosave"), r.autosave);
    r.autosaveMinutes = static_cast<int>(readFloat(*m_settings, QStringLiteral("project/autosaveMinutes"),
                                                   static_cast<float>(r.autosaveMinutes)));
    r.clamp();
    return r;
}

namespace {
constexpr const char* kViewKeys[core::kViewCategoryCount] = {"models", "plate", "raft",
                                                             "stems",  "tips",  "holes"};
} // namespace

core::ViewSettings SettingsStore::loadView() const
{
    core::ViewSettings r;
    for (int i = 0; i < core::kViewCategoryCount; ++i) {
        const QString v = readString(*m_settings, QStringLiteral("view/") + QLatin1String(kViewKeys[i]));
        if (v == QLatin1String("visible")) {
            r.modes[static_cast<std::size_t>(i)] = core::Visibility::Visible;
        } else if (v == QLatin1String("transparent")) {
            r.modes[static_cast<std::size_t>(i)] = core::Visibility::Transparent;
        } else if (v == QLatin1String("hidden")) {
            r.modes[static_cast<std::size_t>(i)] = core::Visibility::Hidden;
        }
    }
    bool ok = false;
    const double opacity = m_settings->value(QStringLiteral("view/opacity")).toDouble(&ok);
    if (ok) {
        r.opacity = opacity;
    }
    r.viewCollapsed = readBool(*m_settings, QStringLiteral("view/viewCollapsed"), r.viewCollapsed);
    r.platesCollapsed = readBool(*m_settings, QStringLiteral("view/platesCollapsed"), r.platesCollapsed);
    r.leftPanelCollapsed = readBool(*m_settings, QStringLiteral("ui/leftCollapsed"), r.leftPanelCollapsed);
    r.rightPanelCollapsed = readBool(*m_settings, QStringLiteral("ui/rightCollapsed"), r.rightPanelCollapsed);
    r.overhangs = readBool(*m_settings, QStringLiteral("view/overhangs"), r.overhangs);
    r.overhangAngle = readFloat(*m_settings, QStringLiteral("view/overhangAngle"), float(r.overhangAngle));
    r.islands = readBool(*m_settings, QStringLiteral("view/islands"), r.islands);
    r.trapped = readBool(*m_settings, QStringLiteral("view/trapped"), r.trapped);
    r.cursorSection = readBool(*m_settings, QStringLiteral("view/cursorSection"), r.cursorSection);
    r.supportCollapsed.clear();
    for (const QString& id : m_settings->value(QStringLiteral("ui/supportCollapsed")).toStringList()) {
        r.supportCollapsed.push_back(id.toStdString());
    }
    r.islandMinPixels = static_cast<int>(
        readFloat(*m_settings, QStringLiteral("view/islandMinPixels"), float(r.islandMinPixels)));
    r.clamp();
    return r;
}

void SettingsStore::save(const core::ViewSettings& v)
{
    core::ViewSettings clamped = v;
    clamped.clamp();
    for (int i = 0; i < core::kViewCategoryCount; ++i) {
        const core::Visibility m = clamped.modes[static_cast<std::size_t>(i)];
        m_settings->setValue(QStringLiteral("view/") + QLatin1String(kViewKeys[i]),
                             m == core::Visibility::Hidden        ? QStringLiteral("hidden")
                             : m == core::Visibility::Transparent ? QStringLiteral("transparent")
                                                                  : QStringLiteral("visible"));
    }
    m_settings->setValue(QStringLiteral("view/opacity"), clamped.opacity);
    m_settings->setValue(QStringLiteral("view/viewCollapsed"), clamped.viewCollapsed);
    m_settings->setValue(QStringLiteral("view/platesCollapsed"), clamped.platesCollapsed);
    m_settings->setValue(QStringLiteral("ui/leftCollapsed"), clamped.leftPanelCollapsed);
    m_settings->setValue(QStringLiteral("ui/rightCollapsed"), clamped.rightPanelCollapsed);
    m_settings->setValue(QStringLiteral("view/overhangs"), clamped.overhangs);
    m_settings->setValue(QStringLiteral("view/overhangAngle"), clamped.overhangAngle);
    m_settings->setValue(QStringLiteral("view/islands"), clamped.islands);
    m_settings->setValue(QStringLiteral("view/islandMinPixels"), clamped.islandMinPixels);
    m_settings->setValue(QStringLiteral("view/trapped"), clamped.trapped);
    m_settings->setValue(QStringLiteral("view/cursorSection"), clamped.cursorSection);
    QStringList collapsed;
    for (const std::string& id : clamped.supportCollapsed) {
        collapsed.append(QString::fromStdString(id));
    }
    m_settings->setValue(QStringLiteral("ui/supportCollapsed"), collapsed);
    writeSchemaVersion();
}

void SettingsStore::save(const core::ProjectSettings& v)
{
    core::ProjectSettings clamped = v;
    clamped.clamp();
    m_settings->setValue(QStringLiteral("project/autosave"), clamped.autosave);
    m_settings->setValue(QStringLiteral("project/autosaveMinutes"), clamped.autosaveMinutes);
    writeSchemaVersion();
}

void SettingsStore::save(const core::ModelSettings& v)
{
    QString unit = QStringLiteral("mm");
    if (v.defaultUnit == core::ModelUnit::Centimeter) {
        unit = QStringLiteral("cm");
    } else if (v.defaultUnit == core::ModelUnit::Inch) {
        unit = QStringLiteral("inch");
    }
    m_settings->setValue(QStringLiteral("import/defaultUnit"), unit); // key kept for compatibility
    core::ModelSettings clamped = v;
    clamped.clamp();
    m_settings->setValue(QStringLiteral("models/arrangeSpacing"), clamped.arrangeSpacing);
    writeSchemaVersion();
}

void SettingsStore::writeSchemaVersion()
{
    m_settings->setValue(QStringLiteral("meta/schemaVersion"), kSchemaVersion);
}

void SettingsStore::sync()
{
    m_settings->sync();
}

QString SettingsStore::fileName() const
{
    return m_settings->fileName();
}

} // namespace resintinker::settings
