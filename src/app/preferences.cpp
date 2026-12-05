#include "preferences.h"

#include <QJSEngine>
#include <QQmlEngine>

using namespace resinforge;

namespace {
Preferences* s_instance = nullptr;
}

Preferences::Preferences(std::unique_ptr<settings::SettingsStore> store, QObject* parent)
    : QObject(parent), m_store(std::move(store)), m_sm(m_store->loadSpaceMouse()), m_mouse(m_store->loadMouse())
{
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
    m_sm = next;
    m_store->save(m_sm);
    emit spaceMouseChanged();
}

void Preferences::updateMouse(core::MouseSettings next)
{
    next.clamp();
    if (next == m_mouse) {
        return;
    }
    m_mouse = next;
    m_store->save(m_mouse);
    emit mouseChanged();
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
    if (section == QLatin1String("spacemouse")) {
        updateSpaceMouse({});
    } else if (section == QLatin1String("mouse")) {
        updateMouse({});
    }
}

void Preferences::sync()
{
    m_store->sync();
}
