#pragma once

// Carry-over from ResinForge, the project's name up to 0.1.0-alpha.5: on the first start of ResinTinker, its
// settings, user profiles and crash-recovery copy are copied (never moved: ResinForge keeps working).

#include <QString>

class QSettings;

namespace resintinker::settings {

// Copies every key of `from` into `to` when `to` has no keys and `from` has some. Returns whether it copied.
bool copySettingsIfEmpty(const QSettings& from, QSettings& to);

// Copies `profiles/` and `recovery/` from `oldDir` into `newDir` when `newDir` has no `profiles/` yet and `oldDir`
// has. A copied `recovery/recovery.rfproj` is renamed to `recovery.rtproj`. Returns whether it copied.
bool copyDataIfMissing(const QString& oldDir, const QString& newDir);

// ResinForge's data folder for ResinTinker's `AppDataLocation` (".../ResinTinker/ResinTinker" →
// ".../ResinForge/ResinForge"); empty if the path does not end that way.
QString legacyDataDir(const QString& newDataDir);

// The whole carry-over with the platform's locations: native settings of organization/application "ResinForge"
// into "ResinTinker", then the data folder. Logs what it copied.
void migrateFromResinForge();

} // namespace resintinker::settings
