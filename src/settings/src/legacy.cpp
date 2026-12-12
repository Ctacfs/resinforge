#include "resintinker/settings/legacy.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace resintinker::settings {

namespace {

const QString kOldName = QStringLiteral("ResinForge");
const QString kNewName = QStringLiteral("ResinTinker");

bool copyTree(const QString& from, const QString& to)
{
    if (!QFileInfo(from).isDir()) {
        return true;
    }
    if (!QDir().mkpath(to)) {
        return false;
    }
    bool ok = true;
    QDirIterator it(from, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString src = it.next();
        const QString dst = to + QLatin1Char('/') + QDir(from).relativeFilePath(src);
        if (it.fileInfo().isDir()) {
            ok = QDir().mkpath(dst) && ok;
        } else if (!QFileInfo::exists(dst)) {
            ok = QFile::copy(src, dst) && ok;
        }
    }
    return ok;
}

} // namespace

bool copySettingsIfEmpty(const QSettings& from, QSettings& to)
{
    if (!to.allKeys().isEmpty()) {
        return false;
    }
    const QStringList keys = from.allKeys();
    if (keys.isEmpty()) {
        return false;
    }
    for (const QString& key : keys) {
        to.setValue(key, from.value(key));
    }
    to.sync();
    return true;
}

bool copyDataIfMissing(const QString& oldDir, const QString& newDir)
{
    if (oldDir.isEmpty() || newDir.isEmpty() || QFileInfo(newDir + QStringLiteral("/profiles")).exists() ||
        !QFileInfo(oldDir + QStringLiteral("/profiles")).isDir()) {
        return false;
    }
    copyTree(oldDir + QStringLiteral("/profiles"), newDir + QStringLiteral("/profiles"));
    const QString recovery = newDir + QStringLiteral("/recovery");
    copyTree(oldDir + QStringLiteral("/recovery"), recovery);
    const QString oldCopy = recovery + QStringLiteral("/recovery.rfproj");
    const QString newCopy = recovery + QStringLiteral("/recovery.rtproj");
    if (QFileInfo::exists(oldCopy) && !QFileInfo::exists(newCopy)) {
        QFile::rename(oldCopy, newCopy);
    }
    return true;
}

QString legacyDataDir(const QString& newDataDir)
{
    const QString tail = kNewName + QLatin1Char('/') + kNewName;
    QString dir = QDir::cleanPath(newDataDir);
    if (!dir.endsWith(tail)) {
        return {};
    }
    dir.chop(tail.size());
    return dir + kOldName + QLatin1Char('/') + kOldName;
}

void migrateFromResinForge()
{
    {
        const QSettings from(QSettings::NativeFormat, QSettings::UserScope, kOldName, kOldName);
        QSettings to(QSettings::NativeFormat, QSettings::UserScope, kNewName, kNewName);
        if (copySettingsIfEmpty(from, to)) {
            qInfo("settings copied from ResinForge: %s", qPrintable(from.fileName()));
        }
    }
    const QString newDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString oldDir = legacyDataDir(newDir);
    if (copyDataIfMissing(oldDir, newDir)) {
        qInfo("profiles and recovery copied from ResinForge: %s", qPrintable(oldDir));
    }
}

} // namespace resintinker::settings
