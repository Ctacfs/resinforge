#include "resintinker/settings/supportprofilestore.hpp"

namespace resintinker::settings {

std::vector<std::pair<QString, core::SupportProfile>> SupportTraits::builtins()
{
    return {{QStringLiteral("builtin:medium"), core::mediumSupports()},
            {QStringLiteral("builtin:light"), core::lightSupports()},
            {QStringLiteral("builtin:heavy"), core::heavySupports()}};
}

const QStringList& SupportTraits::knownKeys()
{
    static const QStringList keys = [] {
        QStringList k{QStringLiteral("name")};
        for (const auto& f : core::supportFields()) {
            k << QString::fromLatin1(f.key);
        }
        return k;
    }();
    return keys;
}

void SupportTraits::write(QJsonObject& o, const core::SupportProfile& p)
{
    o.insert(QStringLiteral("name"), QString::fromStdString(p.name));
    for (const auto& f : core::supportFields()) {
        o.insert(QString::fromLatin1(f.key), p.params.*f.member);
    }
}

void SupportTraits::read(const QJsonObject& o, core::SupportProfile& p)
{
    if (o.contains(QStringLiteral("name"))) {
        p.name = o.value(QStringLiteral("name")).toString().toStdString();
    }
    for (const auto& f : core::supportFields()) {
        const QJsonValue v = o.value(QLatin1String(f.key));
        if (v.isDouble()) {
            p.params.*f.member = v.toDouble();
        }
    }
}

} // namespace resintinker::settings
