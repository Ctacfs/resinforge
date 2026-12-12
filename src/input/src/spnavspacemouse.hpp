#pragma once

#include "resintinker/input/spacemouse.hpp"

#include <QTimer>

class QSocketNotifier;

namespace resintinker::input {

// Talks to spacenavd over its native AF_UNIX socket (works on Wayland and X11).
// Reconnects automatically if the daemon is not running or restarts.
class SpnavSpaceMouse final : public SpaceMouseSource
{
    Q_OBJECT
public:
    explicit SpnavSpaceMouse(QObject* parent = nullptr);
    ~SpnavSpaceMouse() override;

    bool isConnected() const override { return m_connected; }
    QString backendName() const override { return QStringLiteral("spacenavd"); }

private:
    void tryConnect();
    void disconnectDaemon();
    void readEvents();

    QTimer m_reconnectTimer;
    QSocketNotifier* m_notifier = nullptr;
    bool m_connected = false;
};

} // namespace resintinker::input
