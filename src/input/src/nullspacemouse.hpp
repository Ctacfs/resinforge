#pragma once

#include "resintinker/input/spacemouse.hpp"

namespace resintinker::input {

class NullSpaceMouse final : public SpaceMouseSource
{
    Q_OBJECT
public:
    using SpaceMouseSource::SpaceMouseSource;
    bool isConnected() const override { return false; }
    QString backendName() const override { return QStringLiteral("none"); }
};

} // namespace resintinker::input
