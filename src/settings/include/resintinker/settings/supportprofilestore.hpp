#pragma once

#include "resintinker/core/support.hpp"
#include "resintinker/settings/profilestore.hpp"

namespace resintinker::settings {

struct SupportTraits
{
    using Profile = core::SupportProfile;
    static QString kind() { return QStringLiteral("support"); }
    static QString subdir() { return QStringLiteral("supports"); }
    static std::vector<std::pair<QString, Profile>> builtins(); // Medium first (default)
    static void write(QJsonObject& o, const Profile& p);
    static void read(const QJsonObject& o, Profile& p);
    static const QStringList& knownKeys();
    static std::vector<core::FieldError> validate(const Profile& p) { return p.validate(); }
};

using SupportProfileStore = ProfileStore<SupportTraits>;
using SupportEntry = SupportProfileStore::Entry;

} // namespace resintinker::settings
