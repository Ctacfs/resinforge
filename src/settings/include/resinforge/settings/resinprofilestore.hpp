#pragma once

#include "resinforge/core/resin.hpp"
#include "resinforge/settings/profilestore.hpp"

namespace resinforge::settings {

struct ResinTraits
{
    using Profile = core::ResinProfile;
    static QString kind() { return QStringLiteral("resin"); }
    static QString subdir() { return QStringLiteral("resins"); }
    static std::vector<std::pair<QString, Profile>> builtins();
    static void write(QJsonObject& o, const Profile& p);
    static void read(const QJsonObject& o, Profile& p);
    static const QStringList& knownKeys();
    static std::vector<core::FieldError> validate(const Profile& p) { return p.validate(); }
};

using ResinProfileStore = ProfileStore<ResinTraits>;
using ResinEntry = ResinProfileStore::Entry;

} // namespace resinforge::settings
