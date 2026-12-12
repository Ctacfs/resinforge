#include "resintinker/settings/resinprofilestore.hpp"

#include <QJsonArray>

namespace resintinker::settings {

std::vector<std::pair<QString, core::ResinProfile>> ResinTraits::builtins()
{
    return {{QStringLiteral("builtin:generic-standard-mono-4k-0-05"), core::genericMono4KResin()}};
}

const QStringList& ResinTraits::knownKeys()
{
    static const QStringList keys = [] {
        QStringList k{QStringLiteral("name"),   QStringLiteral("vendor"), QStringLiteral("materialType"),
                      QStringLiteral("colour"), QStringLiteral("notes"),  QStringLiteral("bestFor")};
        for (const auto& f : core::resinNumberFields()) {
            k << QString::fromLatin1(f.key);
        }
        return k;
    }();
    return keys;
}

void ResinTraits::write(QJsonObject& o, const core::ResinProfile& p)
{
    o.insert(QStringLiteral("name"), QString::fromStdString(p.name));
    o.insert(QStringLiteral("vendor"), QString::fromStdString(p.vendor));
    o.insert(QStringLiteral("materialType"), QString::fromStdString(p.materialType));
    o.insert(QStringLiteral("colour"), QString::fromStdString(p.colour));
    o.insert(QStringLiteral("notes"), QString::fromStdString(p.notes));
    QJsonArray best;
    for (const auto& b : p.bestFor) {
        best.append(QString::fromStdString(b));
    }
    o.insert(QStringLiteral("bestFor"), best);
    for (const auto& f : core::resinNumberFields()) {
        const double v = f.get(p);
        o.insert(QString::fromLatin1(f.key), f.integer ? QJsonValue(int(v)) : QJsonValue(v));
    }
}

void ResinTraits::read(const QJsonObject& o, core::ResinProfile& p)
{
    auto str = [&](const char* key, std::string& field) {
        if (o.contains(QLatin1String(key))) {
            field = o.value(QLatin1String(key)).toString().toStdString();
        }
    };
    str("name", p.name);
    str("vendor", p.vendor);
    str("materialType", p.materialType);
    str("colour", p.colour);
    str("notes", p.notes);
    if (o.contains(QStringLiteral("bestFor"))) {
        p.bestFor.clear();
        for (const auto& v : o.value(QStringLiteral("bestFor")).toArray()) {
            p.bestFor.push_back(v.toString().toStdString());
        }
    }
    for (const auto& f : core::resinNumberFields()) {
        const QJsonValue v = o.value(QLatin1String(f.key));
        if (v.isDouble()) {
            f.set(p, v.toDouble());
        }
    }
    core::defaultMissingTwoStage(
        p, [&o](std::string_view key) { return o.value(QLatin1String(key.data(), qsizetype(key.size()))).isDouble(); });
}

} // namespace resintinker::settings
