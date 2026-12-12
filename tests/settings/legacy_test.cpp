#include "resintinker/settings/legacy.hpp"

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>

#include <gtest/gtest.h>

using namespace resintinker::settings;

namespace {
void writeFile(const QString& path, const QByteArray& data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write(data);
}
QByteArray readFile(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
} // namespace

TEST(Legacy, SettingsCopiedOnceIntoAnEmptyStore)
{
    QTemporaryDir dir;
    QSettings from(dir.filePath("old.conf"), QSettings::IniFormat);
    from.setValue("spacemouse/sensitivity", 1.7);
    from.setValue("state/recentProjects", "[{\"path\":\"/x/mug.rfproj\"}]");
    from.sync();
    QSettings to(dir.filePath("new.conf"), QSettings::IniFormat);
    EXPECT_TRUE(copySettingsIfEmpty(from, to));
    EXPECT_DOUBLE_EQ(to.value("spacemouse/sensitivity").toDouble(), 1.7);
    EXPECT_EQ(to.value("state/recentProjects").toString(), from.value("state/recentProjects").toString());

    // Changed afterwards in the new store: a second run keeps it.
    to.setValue("spacemouse/sensitivity", 0.5);
    EXPECT_FALSE(copySettingsIfEmpty(from, to));
    EXPECT_DOUBLE_EQ(to.value("spacemouse/sensitivity").toDouble(), 0.5);
    // The old store is untouched.
    EXPECT_DOUBLE_EQ(from.value("spacemouse/sensitivity").toDouble(), 1.7);
}

TEST(Legacy, NothingToCopyFromAnEmptyStore)
{
    QTemporaryDir dir;
    const QSettings from(dir.filePath("old.conf"), QSettings::IniFormat);
    QSettings to(dir.filePath("new.conf"), QSettings::IniFormat);
    EXPECT_FALSE(copySettingsIfEmpty(from, to));
    EXPECT_TRUE(to.allKeys().isEmpty());
}

TEST(Legacy, ProfilesAndRecoveryCopied)
{
    QTemporaryDir dir;
    const QString oldDir = dir.filePath("ResinForge/ResinForge");
    const QString newDir = dir.filePath("ResinTinker/ResinTinker");
    writeFile(oldDir + "/profiles/printers/my-mono.json", "{\"name\":\"My Mono\"}");
    writeFile(oldDir + "/profiles/resins/grey.json", "{\"name\":\"Grey\"}");
    writeFile(oldDir + "/recovery/recovery.rfproj", "zip");
    EXPECT_EQ(legacyDataDir(newDir), QDir::cleanPath(oldDir));

    EXPECT_TRUE(copyDataIfMissing(oldDir, newDir));
    EXPECT_EQ(readFile(newDir + "/profiles/printers/my-mono.json"), "{\"name\":\"My Mono\"}");
    EXPECT_EQ(readFile(newDir + "/profiles/resins/grey.json"), "{\"name\":\"Grey\"}");
    EXPECT_EQ(readFile(newDir + "/recovery/recovery.rtproj"), "zip");
    EXPECT_FALSE(QFileInfo::exists(newDir + "/recovery/recovery.rfproj"));
    // ResinForge's files stay.
    EXPECT_TRUE(QFileInfo::exists(oldDir + "/profiles/printers/my-mono.json"));
    EXPECT_TRUE(QFileInfo::exists(oldDir + "/recovery/recovery.rfproj"));

    // Once: new profiles are not overwritten later.
    writeFile(newDir + "/profiles/printers/my-mono.json", "{\"name\":\"Edited\"}");
    EXPECT_FALSE(copyDataIfMissing(oldDir, newDir));
    EXPECT_EQ(readFile(newDir + "/profiles/printers/my-mono.json"), "{\"name\":\"Edited\"}");
}

TEST(Legacy, NoOldDataOrUnexpectedLocation)
{
    QTemporaryDir dir;
    EXPECT_FALSE(copyDataIfMissing(dir.filePath("ResinForge/ResinForge"), dir.filePath("ResinTinker/ResinTinker")));
    EXPECT_TRUE(legacyDataDir(dir.filePath("Other/App")).isEmpty());
}
