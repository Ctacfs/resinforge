#pragma once

// Printer profiles on disk: built-in profiles (read-only, from code) and user profiles as one JSON file per
// profile in a directory (default: <AppDataLocation>/profiles/printers). Qt Core only.

#include "resinforge/core/printer.hpp"

#include <QString>
#include <QStringList>
#include <vector>

namespace resinforge::settings {

struct PrinterEntry
{
    QString id; // "builtin:<slug>" or "user:<file stem>"
    core::PrinterProfile profile;
    bool builtin = false;
    QString filePath; // user profiles only
};

struct StoreResult
{
    QString id;    // affected profile on success
    QString error; // empty on success
    std::vector<core::FieldError> fieldErrors;
    [[nodiscard]] bool ok() const { return error.isEmpty(); }
};

class PrinterProfileStore
{
public:
    explicit PrinterProfileStore(QString directory = defaultDirectory());

    static QString defaultDirectory();
    static QString defaultId(); // the built-in Photon Mono 4K

    // Re-reads the directory. Unreadable files are skipped and reported in warnings().
    void reload();
    [[nodiscard]] const QStringList& warnings() const { return m_warnings; }
    [[nodiscard]] const QString& directory() const { return m_dir; }

    // Built-in profiles first, then user profiles by name.
    [[nodiscard]] const std::vector<PrinterEntry>& entries() const { return m_entries; }
    [[nodiscard]] const PrinterEntry* find(const QString& id) const;

    // New user profile; the name is made unique ("Name (2)") if taken.
    StoreResult create(core::PrinterProfile profile);
    // Validates and writes a user profile (name must be unique among user profiles).
    StoreResult save(const QString& id, const core::PrinterProfile& profile);
    StoreResult remove(const QString& id);
    [[nodiscard]] QString uniqueName(const QString& base, const QString& exceptId = {}) const;

    static QByteArray toJson(const core::PrinterProfile& p);
    // Returns false (and an error) for invalid JSON or a different kind of file.
    static bool fromJson(const QByteArray& data, core::PrinterProfile& out, QString* error);

private:
    StoreResult write(const QString& path, const core::PrinterProfile& p);
    void sortEntries();

    QString m_dir;
    std::vector<PrinterEntry> m_entries;
    QStringList m_warnings;
};

} // namespace resinforge::settings
