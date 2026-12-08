#include "preferences.h"

#include <QJSEngine>
#include <QQmlEngine>

using namespace resinforge;

namespace {
Preferences* s_instance = nullptr;
}

Preferences::Preferences(std::unique_ptr<settings::SettingsStore> store, QObject* parent)
    : QObject(parent), m_store(std::move(store)), m_sm(m_store->loadSpaceMouse()),
      m_mouse(m_store->loadMouse()), m_appliedSm(m_sm), m_appliedMouse(m_mouse),
      m_models(m_store->loadModels()), m_appliedModels(m_models), m_nav(m_store->loadNavigation()),
      m_appliedNav(m_nav)
{
    m_project = m_store->loadProject();
    m_view = m_store->loadView();
    m_appliedProject = m_project;
    Q_ASSERT(!s_instance);
    s_instance = this;
}

Preferences::~Preferences()
{
    m_store->sync();
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

Preferences* Preferences::instance()
{
    return s_instance;
}

Preferences* Preferences::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QString Preferences::fileName() const
{
    return m_store->fileName();
}

void Preferences::updateSpaceMouse(core::SpaceMouseSettings next)
{
    next.clamp();
    if (next == m_sm) {
        return;
    }
    const bool wasDirty = dirty();
    m_sm = next;
    emit spaceMouseChanged();
    if (dirty() != wasDirty) {
        emit dirtyChanged();
    }
}

void Preferences::updateMouse(core::MouseSettings next)
{
    next.clamp();
    if (next == m_mouse) {
        return;
    }
    const bool wasDirty = dirty();
    m_mouse = next;
    emit mouseChanged();
    if (dirty() != wasDirty) {
        emit dirtyChanged();
    }
}

void Preferences::updateNavigation(core::NavigationSettings next)
{
    next.clamp();
    if (next == m_nav) {
        return;
    }
    const bool wasDirty = dirty();
    m_nav = next;
    emit navigationChanged();
    if (dirty() != wasDirty) {
        emit dirtyChanged();
    }
}

void Preferences::setNavDoubleClickPivot(bool v)
{
    auto n = m_nav;
    n.doubleClickPivot = v;
    updateNavigation(n);
}

void Preferences::setNavShowPivot(bool v)
{
    auto n = m_nav;
    n.showPivot = v;
    updateNavigation(n);
}

void Preferences::setNavCloseRange(double v)
{
    auto n = m_nav;
    n.closeRangeMm = static_cast<float>(v);
    updateNavigation(n);
}

void Preferences::updateModels(core::ModelSettings next)
{
    if (next == m_models) {
        return;
    }
    const bool wasDirty = dirty();
    m_models = next;
    emit modelsChanged();
    if (dirty() != wasDirty) {
        emit dirtyChanged();
    }
}

void Preferences::updateProject(core::ProjectSettings next)
{
    next.clamp();
    if (next == m_project) {
        return;
    }
    const bool wasDirty = dirty();
    m_project = next;
    emit projectChanged();
    if (dirty() != wasDirty) {
        emit dirtyChanged();
    }
}

void Preferences::setProjectAutosave(bool v)
{
    auto s = m_project;
    s.autosave = v;
    updateProject(s);
}

void Preferences::setProjectAutosaveMinutes(int v)
{
    auto s = m_project;
    s.autosaveMinutes = v;
    updateProject(s);
}

void Preferences::setImportDefaultUnit(int v)
{
    auto s = m_models;
    s.defaultUnit = (v == 1) ? core::ModelUnit::Centimeter
                             : (v == 2 ? core::ModelUnit::Inch : core::ModelUnit::Millimeter);
    updateModels(s);
}

void Preferences::setModelSpacing(double v)
{
    auto s = m_models;
    s.arrangeSpacing = v;
    s.clamp();
    updateModels(s);
}

void Preferences::setSmCameraMode(bool v)
{
    auto s = m_sm;
    s.mode = v ? core::SpaceMouseMode::Camera : core::SpaceMouseMode::Object;
    updateSpaceMouse(s);
}

void Preferences::setSmRoll(bool v)
{
    auto s = m_sm;
    s.roll = v;
    updateSpaceMouse(s);
}

void Preferences::setSmInvert(std::size_t axis, bool v)
{
    auto s = m_sm;
    s.invert[axis] = v;
    updateSpaceMouse(s);
}

void Preferences::setSmSensitivity(double v)
{
    auto s = m_sm;
    s.sensitivity = static_cast<float>(v);
    updateSpaceMouse(s);
}

void Preferences::setSmTranslationSpeed(double v)
{
    auto s = m_sm;
    s.translationSpeed = static_cast<float>(v);
    updateSpaceMouse(s);
}

void Preferences::setSmRotationSpeed(double v)
{
    auto s = m_sm;
    s.rotationSpeed = static_cast<float>(v);
    updateSpaceMouse(s);
}

void Preferences::setSmDeadZone(double v)
{
    auto s = m_sm;
    s.deadZone = static_cast<float>(v);
    updateSpaceMouse(s);
}

void Preferences::setMouseOrbitMiddle(bool v)
{
    auto m = m_mouse;
    m.orbitButton = v ? core::OrbitButton::Middle : core::OrbitButton::Left;
    updateMouse(m);
}

void Preferences::setMouseInvertWheel(bool v)
{
    auto m = m_mouse;
    m.invertWheel = v;
    updateMouse(m);
}

void Preferences::setMouseZoomToCursor(bool v)
{
    auto m = m_mouse;
    m.zoomToCursor = v;
    updateMouse(m);
}

void Preferences::setMouseOrbitSpeed(double v)
{
    auto m = m_mouse;
    m.orbitSpeed = static_cast<float>(v);
    updateMouse(m);
}

void Preferences::restoreDefaults(const QString& section)
{
    if (section == QLatin1String("navigation")) {
        updateNavigation({});
    } else if (section == QLatin1String("spacemouse")) {
        updateSpaceMouse({});
    } else if (section == QLatin1String("mouse")) {
        updateMouse({});
    } else if (section == QLatin1String("models") || section == QLatin1String("import")) {
        updateModels({});
    } else if (section == QLatin1String("project")) {
        updateProject({});
    }
}

void Preferences::apply()
{
    if (!dirty()) {
        return;
    }
    m_store->save(m_sm);
    m_store->save(m_mouse);
    m_store->save(m_models);
    m_store->save(m_nav);
    m_store->save(m_project);
    m_store->sync();
    m_appliedProject = m_project;
    m_appliedNav = m_nav;
    m_appliedSm = m_sm;
    m_appliedMouse = m_mouse;
    m_appliedModels = m_models;
    emit dirtyChanged();
}

void Preferences::revert()
{
    updateSpaceMouse(m_appliedSm);
    updateMouse(m_appliedMouse);
    updateModels(m_appliedModels);
    updateNavigation(m_appliedNav);
    updateProject(m_appliedProject);
}

void Preferences::saveModelSpacing(double mm)
{
    core::ModelSettings applied = m_appliedModels;
    applied.arrangeSpacing = mm;
    applied.clamp();
    m_store->save(applied);
    m_store->sync();
    const bool wasDirty = dirty();
    m_appliedModels = applied;
    m_models.arrangeSpacing = applied.arrangeSpacing;
    emit modelsChanged(); // also when unchanged, so the field re-reads a clamped value
    if (dirty() != wasDirty) {
        emit dirtyChanged();
    }
}

QString Preferences::currentPrinter() const
{
    return m_store->loadCurrentPrinter();
}

void Preferences::saveCurrentPrinter(const QString& id)
{
    m_store->saveCurrentPrinter(id);
    m_store->sync();
}

QString Preferences::loadState(const QString& key) const
{
    return m_store->loadState(key);
}

void Preferences::saveState(const QString& key, const QString& value)
{
    m_store->saveState(key, value);
    m_store->sync();
}

QVariantList Preferences::viewModes() const
{
    QVariantList out;
    for (const auto m : m_view.modes) {
        out.append(static_cast<int>(m));
    }
    return out;
}

void Preferences::setViewMode(int category, int mode)
{
    if (category < 0 || category >= resinforge::core::kViewCategoryCount || mode < 0 || mode > 2) {
        return;
    }
    auto v = m_view;
    v.modes[static_cast<std::size_t>(category)] = static_cast<resinforge::core::Visibility>(mode);
    updateView(v);
}

void Preferences::setViewOpacity(double value)
{
    auto v = m_view;
    v.opacity = value;
    updateView(v);
}

void Preferences::setViewCollapsed(bool value)
{
    auto v = m_view;
    v.viewCollapsed = value;
    updateView(v);
}

void Preferences::setLeftPanelCollapsed(bool value)
{
    auto v = m_view;
    v.leftPanelCollapsed = value;
    updateView(v);
}

void Preferences::setRightPanelCollapsed(bool value)
{
    auto v = m_view;
    v.rightPanelCollapsed = value;
    updateView(v);
}

void Preferences::setPlatesCollapsed(bool value)
{
    auto v = m_view;
    v.platesCollapsed = value;
    updateView(v);
}

void Preferences::setViewOverhangs(bool value)
{
    auto v = m_view;
    v.overhangs = value;
    updateView(v);
}

void Preferences::setViewOverhangAngle(double value)
{
    auto v = m_view;
    v.overhangAngle = value;
    updateView(v);
}

void Preferences::setViewIslands(bool value)
{
    auto v = m_view;
    v.islands = value;
    updateView(v);
}

void Preferences::setViewTrapped(bool value)
{
    auto v = m_view;
    v.trapped = value;
    updateView(v);
}

void Preferences::setViewCursorSection(bool value)
{
    auto v = m_view;
    v.cursorSection = value;
    updateView(v);
}

void Preferences::setViewIslandMinPixels(int value)
{
    auto v = m_view;
    v.islandMinPixels = value;
    updateView(v);
}

void Preferences::updateView(resinforge::core::ViewSettings next)
{
    next.clamp();
    if (next == m_view) {
        return;
    }
    m_view = next;
    m_store->save(m_view); // view state is saved right away (no OK/Cancel)
    emit viewChanged();
}

void Preferences::sync()
{
    m_store->sync();
}
