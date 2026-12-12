#pragma once

// Profiles on disk, generic over the profile kind (printers, resins): built-in profiles (read-only, from
// code) and user profiles as one versioned JSON file per profile in a directory. Qt Core only.
//
// Traits must provide:
//   using Profile;                         // with std::string name and std::map<std::string,std::string>
//   extra static QString kind();                 // "printer" static QString subdir();               //
//   "printers" static std::vector<std::pair<QString, Profile>> builtins(); // first = default static void
//   write(QJsonObject&, const Profile&); static void read(const QJsonObject&, Profile&);              //
//   starts from the default profile static const QStringList& knownKeys(); // JSON keys handled by read/write
//   (besides format/kind) static std::vector<core::FieldError> validate(const Profile&);

#include "resintinker/core/printer.hpp"

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace resintinker::settings {

struct StoreResult
{
    QString id;    // affected profile on success
    QString error; // empty on success
    std::vector<core::FieldError> fieldErrors;
    [[nodiscard]] bool ok() const { return error.isEmpty(); }
};

namespace detail {
QString profilesRoot();
QString slug(const QString& name, const QString& fallback);
bool readFile(const QString& path, QByteArray& data);
bool writeFile(const QString& path, const QByteArray& data, QString* error);
bool removeFile(const QString& path);
bool makeDir(const QString& path);
QStringList jsonFiles(const QString& dir);
bool fileExists(const QString& path);
QString completeBaseName(const QString& path);
// JSON envelope: format/kind check, unknown keys <-> extra.
bool parseEnvelope(const QByteArray& data, const QString& kind, QJsonObject& out, QString* error);
QByteArray writeEnvelope(QJsonObject o, const QString& kind, const std::map<std::string, std::string>& extra);
std::map<std::string, std::string> unknownKeys(const QJsonObject& o, const QStringList& known);
} // namespace detail

template <class Traits> class ProfileStore
{
public:
    using Profile = typename Traits::Profile;
    struct Entry
    {
        QString id; // "builtin:<slug>" or "user:<file stem>"
        Profile profile;
        bool builtin = false;
        QString filePath; // user profiles only
    };

    explicit ProfileStore(QString directory = defaultDirectory()) : m_dir(std::move(directory)) { reload(); }

    static QString defaultDirectory() { return directoryIn(detail::profilesRoot()); }
    static QString directoryIn(const QString& root) { return root + QLatin1Char('/') + Traits::subdir(); }
    static QString defaultId() { return Traits::builtins().front().first; }

    void reload()
    {
        m_entries.clear();
        m_warnings.clear();
        for (auto& [id, p] : Traits::builtins()) {
            m_entries.push_back({id, p, true, {}});
        }
        for (const QString& path : detail::jsonFiles(m_dir)) {
            const QString file = path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
            QByteArray data;
            if (!detail::readFile(path, data)) {
                m_warnings << QStringLiteral("%1: cannot be read").arg(file);
                continue;
            }
            Profile p;
            QString error;
            if (!fromJson(data, p, &error)) {
                m_warnings << QStringLiteral("%1: %2").arg(file, error);
                continue;
            }
            m_entries.push_back(
                {QStringLiteral("user:") + detail::completeBaseName(path), std::move(p), false, path});
        }
        sortEntries();
    }

    [[nodiscard]] const QStringList& warnings() const { return m_warnings; }
    [[nodiscard]] const QString& directory() const { return m_dir; }
    [[nodiscard]] const std::vector<Entry>& entries() const { return m_entries; }

    [[nodiscard]] const Entry* find(const QString& id) const
    {
        const auto it =
            std::find_if(m_entries.begin(), m_entries.end(), [&](const Entry& e) { return e.id == id; });
        return it == m_entries.end() ? nullptr : &*it;
    }

    [[nodiscard]] QString uniqueName(const QString& base, const QString& exceptId = {}) const
    {
        auto taken = [&](const QString& n) {
            return std::any_of(m_entries.begin(), m_entries.end(), [&](const Entry& e) {
                return e.id != exceptId &&
                       QString::fromStdString(e.profile.name).compare(n, Qt::CaseInsensitive) == 0;
            });
        };
        const QString trimmed = base.trimmed();
        if (!taken(trimmed)) {
            return trimmed;
        }
        for (int i = 2;; ++i) {
            const QString n = QStringLiteral("%1 (%2)").arg(trimmed).arg(i);
            if (!taken(n)) {
                return n;
            }
        }
    }

    // New user profile; the name is made unique ("Name (2)") if taken.
    StoreResult create(Profile profile)
    {
        profile.name = uniqueName(QString::fromStdString(profile.name)).toStdString();
        if (!detail::makeDir(m_dir)) {
            return {{}, QStringLiteral("Cannot create %1").arg(m_dir), {}};
        }
        const QString stem = detail::slug(QString::fromStdString(profile.name), Traits::kind());
        QString path = m_dir + QLatin1Char('/') + stem + QStringLiteral(".json");
        for (int i = 2; detail::fileExists(path); ++i) {
            path = m_dir + QLatin1Char('/') + stem + QStringLiteral("-%1.json").arg(i);
        }
        QString error;
        if (!detail::writeFile(path, toJson(profile), &error)) {
            return {{}, error, {}};
        }
        const QString id = QStringLiteral("user:") + detail::completeBaseName(path);
        m_entries.push_back({id, std::move(profile), false, path});
        sortEntries();
        return {id, {}, {}};
    }

    // Validates and writes a user profile (the name must be unique).
    StoreResult save(const QString& id, const Profile& profile)
    {
        const auto it =
            std::find_if(m_entries.begin(), m_entries.end(), [&](const Entry& e) { return e.id == id; });
        if (it == m_entries.end()) {
            return {id, QStringLiteral("Unknown profile"), {}};
        }
        if (it->builtin) {
            return {id, QStringLiteral("Built-in profiles are read-only; save a copy to make changes"), {}};
        }
        Profile p = profile;
        p.name = QString::fromStdString(p.name).trimmed().toStdString();
        if (auto errors = Traits::validate(p); !errors.empty()) {
            return {id, QStringLiteral("Invalid values"), std::move(errors)};
        }
        if (uniqueName(QString::fromStdString(p.name), id) != QString::fromStdString(p.name)) {
            return {
                id,
                QStringLiteral("Another profile is already named \"%1\"").arg(QString::fromStdString(p.name)),
                {{"name", "is already used by another profile"}}};
        }
        QString error;
        if (!detail::writeFile(it->filePath, toJson(p), &error)) {
            return {id, error, {}};
        }
        it->profile = std::move(p);
        sortEntries();
        return {id, {}, {}};
    }

    StoreResult remove(const QString& id)
    {
        const auto it =
            std::find_if(m_entries.begin(), m_entries.end(), [&](const Entry& e) { return e.id == id; });
        if (it == m_entries.end() || it->builtin) {
            return {id, QStringLiteral("Only user profiles can be deleted"), {}};
        }
        if (!detail::removeFile(it->filePath)) {
            return {id, QStringLiteral("Cannot delete %1").arg(it->filePath), {}};
        }
        m_entries.erase(it);
        return {id, {}, {}};
    }

    static QByteArray toJson(const Profile& p)
    {
        QJsonObject o;
        Traits::write(o, p);
        return detail::writeEnvelope(std::move(o), Traits::kind(), p.extra);
    }

    static bool fromJson(const QByteArray& data, Profile& out, QString* error)
    {
        QJsonObject o;
        if (!detail::parseEnvelope(data, Traits::kind(), o, error)) {
            return false;
        }
        Profile p = Traits::builtins().front().second;
        p.extra.clear();
        Traits::read(o, p);
        p.extra = detail::unknownKeys(o, Traits::knownKeys());
        if (const auto errors = Traits::validate(p); !errors.empty()) {
            if (error) {
                *error = QStringLiteral("invalid value: %1 %2")
                             .arg(QString::fromStdString(errors.front().field),
                                  QString::fromStdString(errors.front().message));
            }
            return false;
        }
        out = std::move(p);
        return true;
    }

private:
    void sortEntries()
    {
        std::stable_sort(m_entries.begin(), m_entries.end(), [](const Entry& a, const Entry& b) {
            if (a.builtin != b.builtin) {
                return a.builtin;
            }
            return QString::compare(QString::fromStdString(a.profile.name),
                                    QString::fromStdString(b.profile.name), Qt::CaseInsensitive) < 0;
        });
    }

    QString m_dir;
    std::vector<Entry> m_entries;
    QStringList m_warnings;
};

} // namespace resintinker::settings
