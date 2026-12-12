#include "recentlist.h"

#include "preferences.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

std::vector<RecentList::Entry> RecentList::parse(const QString& stored)
{
    std::vector<Entry> out;
    const QString s = stored.trimmed();
    if (s.isEmpty()) {
        return out;
    }
    if (s.startsWith(QLatin1Char('['))) {
        const QJsonArray arr = QJsonDocument::fromJson(s.toUtf8()).array();
        for (const QJsonValue& v : arr) {
            const QJsonObject o = v.toObject();
            const QString path = o.value(QStringLiteral("path")).toString();
            if (!path.isEmpty()) {
                out.push_back({path, QDateTime::fromString(o.value(QStringLiteral("used")).toString(), Qt::ISODate)});
            }
        }
        return out;
    }
    for (const QString& line : s.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        out.push_back({line.trimmed(), {}});
    }
    return out;
}

QString RecentList::serialize(const std::vector<Entry>& entries)
{
    QJsonArray arr;
    for (const Entry& e : entries) {
        QJsonObject o{{QStringLiteral("path"), e.path}};
        if (e.used.isValid()) {
            o.insert(QStringLiteral("used"), e.used.toUTC().toString(Qt::ISODate));
        }
        arr.append(o);
    }
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

void RecentList::load()
{
    if (Preferences* prefs = Preferences::instance()) {
        m_entries = parse(prefs->loadState(m_key));
        if (int(m_entries.size()) > m_max) {
            m_entries.resize(std::size_t(m_max));
        }
    }
}

void RecentList::add(const QString& path)
{
    const QString abs = QFileInfo(path).absoluteFilePath();
    std::erase_if(m_entries, [&](const Entry& e) { return e.path == abs; });
    m_entries.insert(m_entries.begin(), Entry{abs, QDateTime::currentDateTimeUtc()});
    if (int(m_entries.size()) > m_max) {
        m_entries.resize(std::size_t(m_max));
    }
    save();
}

bool RecentList::remove(const QString& path)
{
    const auto n = std::erase_if(m_entries, [&](const Entry& e) { return e.path == path; });
    if (n > 0) {
        save();
    }
    return n > 0;
}

QStringList RecentList::paths(int limit) const
{
    QStringList out;
    for (const Entry& e : m_entries) {
        if (limit >= 0 && out.size() >= limit) {
            break;
        }
        out.append(e.path);
    }
    return out;
}

void RecentList::save() const
{
    if (Preferences* prefs = Preferences::instance()) {
        prefs->saveState(m_key, serialize(m_entries));
    }
}
