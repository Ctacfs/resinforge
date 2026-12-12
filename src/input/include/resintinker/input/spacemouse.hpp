#pragma once

#include <QObject>

#include <memory>

namespace resintinker::input {

// Six-axis state, each axis normalized to [-1, 1].
// Axes follow the device: X right, Y up, Z towards the user; rotations about those axes.
struct SpaceMouseState
{
    float tx = 0, ty = 0, tz = 0;
    float rx = 0, ry = 0, rz = 0;
};

// Platform-neutral SpaceMouse source. Backends: libspnav (Linux), null (fallback).
class SpaceMouseSource : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    ~SpaceMouseSource() override = default;

    [[nodiscard]] virtual bool isConnected() const = 0;
    [[nodiscard]] virtual QString backendName() const = 0;

    // Creates the best available backend for this platform.
    static std::unique_ptr<SpaceMouseSource> create(QObject* parent = nullptr);

signals:
    void connectedChanged(bool connected);
    void motion(const resintinker::input::SpaceMouseState& state);
    void button(int index, bool pressed);
};

} // namespace resintinker::input
