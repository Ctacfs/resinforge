#pragma once

#include "resintinker/core/printer.hpp"
#include "resintinker/settings/profilestore.hpp"

namespace resintinker::settings {

struct PrinterTraits
{
    using Profile = core::PrinterProfile;
    static QString kind() { return QStringLiteral("printer"); }
    static QString subdir() { return QStringLiteral("printers"); }
    static std::vector<std::pair<QString, Profile>> builtins();
    static void write(QJsonObject& o, const Profile& p);
    static void read(const QJsonObject& o, Profile& p);
    static const QStringList& knownKeys();
    static std::vector<core::FieldError> validate(const Profile& p) { return p.validate(); }
};

using PrinterProfileStore = ProfileStore<PrinterTraits>;
using PrinterEntry = PrinterProfileStore::Entry;

} // namespace resintinker::settings
