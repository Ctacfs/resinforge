#pragma once

// Most recently used files with the time of last use, kept in the settings' state (JSON
// `[{"path": ..., "used": ISO time}]`; an older plain list of paths, one per line, is read without times).

#include <QDateTime>
#include <QString>
#include <QStringList>

#include <vector>

class RecentList
{
public:
    struct Entry
    {
        QString path;  // absolute
        QDateTime used; // invalid for entries from an older list
    };

    RecentList(QString stateKey, int maxEntries) : m_key(std::move(stateKey)), m_max(maxEntries) {}

    // Reads the list from Preferences (no-op without a Preferences instance).
    void load();
    // Moves `path` to the front with the current time and saves.
    void add(const QString& path);
    // Removes `path` (the file is not touched) and saves; false when it was not in the list.
    bool remove(const QString& path);

    const std::vector<Entry>& entries() const { return m_entries; }
    QStringList paths(int limit = -1) const;

    static std::vector<Entry> parse(const QString& stored);
    static QString serialize(const std::vector<Entry>& entries);

private:
    void save() const;

    QString m_key;
    int m_max;
    std::vector<Entry> m_entries;
};
