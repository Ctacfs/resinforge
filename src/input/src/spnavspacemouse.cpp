#include "spnavspacemouse.hpp"

#include <QLoggingCategory>
#include <QSocketNotifier>

#include <algorithm>

#include <spnav.h>
#include <sys/socket.h>

Q_LOGGING_CATEGORY(lcSpnav, "resintinker.input.spnav")

namespace resintinker::input {
namespace {
constexpr int kReconnectIntervalMs = 3000;
// Full deflection reported by spacenavd for 3Dconnexion devices is roughly +-350.
constexpr float kFullScale = 350.0f;

float normalizeAxis(int v)
{
    return std::clamp(static_cast<float>(v) / kFullScale, -1.0f, 1.0f);
}
} // namespace

SpnavSpaceMouse::SpnavSpaceMouse(QObject* parent) : SpaceMouseSource(parent)
{
    m_reconnectTimer.setInterval(kReconnectIntervalMs);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &SpnavSpaceMouse::tryConnect);
    tryConnect();
}

SpnavSpaceMouse::~SpnavSpaceMouse()
{
    if (m_connected) {
        delete m_notifier;
        spnav_close();
    }
}

void SpnavSpaceMouse::tryConnect()
{
    if (m_connected) {
        return;
    }
    if (spnav_open() == -1) {
        if (!m_reconnectTimer.isActive()) {
            qCInfo(lcSpnav) << "spacenavd not available; will retry every" << kReconnectIntervalMs / 1000 << "s";
            m_reconnectTimer.start();
        }
        return;
    }
    m_reconnectTimer.stop();
    spnav_client_name("ResinTinker");
    m_notifier = new QSocketNotifier(spnav_fd(), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &SpnavSpaceMouse::readEvents);
    m_connected = true;

    char name[128] = {};
    if (spnav_dev_name(name, sizeof(name)) < 0) {
        name[0] = '\0';
    }
    qCInfo(lcSpnav) << "connected to spacenavd, device:" << (name[0] ? name : "(none)");
    emit connectedChanged(true);
}

void SpnavSpaceMouse::disconnectDaemon()
{
    if (!m_connected) {
        return;
    }
    m_notifier->setEnabled(false);
    m_notifier->deleteLater();
    m_notifier = nullptr;
    spnav_close();
    m_connected = false;
    qCInfo(lcSpnav) << "lost connection to spacenavd";
    emit motion({}); // stop any ongoing motion
    emit connectedChanged(false);
    m_reconnectTimer.start();
}

void SpnavSpaceMouse::readEvents()
{
    spnav_event ev;
    bool any = false;
    while (spnav_poll_event(&ev) > 0) {
        any = true;
        switch (ev.type) {
        case SPNAV_EVENT_MOTION:
            qCDebug(lcSpnav, "motion t=(%d, %d, %d) r=(%d, %d, %d)", ev.motion.x, ev.motion.y, ev.motion.z,
                    ev.motion.rx, ev.motion.ry, ev.motion.rz);
            emit motion({normalizeAxis(ev.motion.x), normalizeAxis(ev.motion.y), normalizeAxis(ev.motion.z),
                         normalizeAxis(ev.motion.rx), normalizeAxis(ev.motion.ry), normalizeAxis(ev.motion.rz)});
            break;
        case SPNAV_EVENT_BUTTON:
            qCDebug(lcSpnav, "button %d %s", ev.button.bnum, ev.button.press ? "pressed" : "released");
            emit button(ev.button.bnum, ev.button.press != 0);
            break;
        default:
            break;
        }
    }
    if (!any) {
        // Readable but no events: check whether the daemon closed the socket.
        char c;
        if (recv(spnav_fd(), &c, 1, MSG_PEEK | MSG_DONTWAIT) == 0) {
            disconnectDaemon();
        }
    }
}

} // namespace resintinker::input
