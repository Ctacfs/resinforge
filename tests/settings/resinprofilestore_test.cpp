#include "resintinker/settings/resinprofilestore.hpp"
#include "resintinker/settings/settingsstore.hpp"

#include <QFile>
#include <QTemporaryDir>
#include <gtest/gtest.h>

using namespace resintinker;
using settings::ResinProfileStore;

TEST(ResinProfileStore, BuiltinSaveAsReloadAndUnknownKeys)
{
    QTemporaryDir tmp;
    const QString dir = ResinProfileStore::directoryIn(tmp.path());
    EXPECT_TRUE(dir.endsWith("/resins"));
    ResinProfileStore store(dir);
    ASSERT_EQ(store.entries().size(), 1u);
    EXPECT_EQ(store.entries()[0].id, ResinProfileStore::defaultId());
    core::ResinProfile r = store.entries()[0].profile;
    r.name = "My grey";
    r.normalExposureS = 2.2;
    r.bestFor = {"A", "B"};
    const auto created = store.create(r);
    ASSERT_TRUE(created.ok()) << created.error.toStdString();
    EXPECT_FALSE(store.save(ResinProfileStore::defaultId(), r).ok());

    // A newer file with an unknown key keeps it on save.
    QFile f(store.find(created.id)->filePath);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    QByteArray json = f.readAll();
    f.close();
    json.replace("\"kind\"", "\"futureKnob\": 42, \"kind\"");
    ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(json);
    f.close();

    ResinProfileStore again(dir);
    const auto* e = again.find(created.id);
    ASSERT_TRUE(e);
    EXPECT_DOUBLE_EQ(e->profile.normalExposureS, 2.2);
    EXPECT_EQ(e->profile.bestFor, (std::vector<std::string>{"A", "B"}));
    core::ResinProfile edited = e->profile;
    edited.notes = "x";
    ASSERT_TRUE(again.save(created.id, edited).ok());
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    EXPECT_TRUE(f.readAll().contains("\"futureKnob\": 42"));
}

TEST(ResinProfileStore, OldFileIsSingleStage)
{
    QTemporaryDir tmp;
    QFile f(tmp.path() + "/old.json");
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write(R"({"format":1,"kind":"resin","name":"Old","bottomLiftHeightMm":7,"normalLiftHeightMm":5,)"
            R"("retractSpeedMmS":2.5})");
    f.close();
    ResinProfileStore store(tmp.path());
    const auto* e = store.find("user:old");
    ASSERT_TRUE(e);
    const core::ResinProfile& r = e->profile;
    EXPECT_EQ(r.bottomLift2HeightMm, 0.0);
    EXPECT_EQ(r.normalLift2HeightMm, 0.0);
    EXPECT_EQ(r.bottomRetractSpeedMmS, 2.5);
    EXPECT_EQ(r.bottomRetract2SpeedMmS, 2.5);
    EXPECT_EQ(r.retract2SpeedMmS, 2.5);
    EXPECT_EQ(r.bottomRetract2HeightMm, 7.0);
    EXPECT_EQ(r.normalRetract2HeightMm, 5.0);
}

TEST(ResinProfileStore, InvalidValuesRefused)
{
    QTemporaryDir tmp;
    ResinProfileStore store(tmp.path());
    const auto created = store.create(core::genericMono4KResin());
    core::ResinProfile r = store.find(created.id)->profile;
    r.normalExposureS = 0;
    const auto res = store.save(created.id, r);
    EXPECT_FALSE(res.ok());
    ASSERT_EQ(res.fieldErrors.size(), 1u);
    EXPECT_EQ(res.fieldErrors[0].field, "normalExposureS");
}

TEST(SettingsStore, StateValues)
{
    QTemporaryDir tmp;
    const QString file = tmp.path() + "/rf.conf";
    {
        settings::SettingsStore s(file);
        s.saveState("resin/current", "user:my-grey");
        s.saveState("resin/pending/user:my-grey", R"({"normalExposureS":2.2})");
        s.saveState("gone", "x");
        s.saveState("gone", "");
        s.sync();
    }
    settings::SettingsStore s(file);
    EXPECT_EQ(s.loadState("resin/current"), "user:my-grey");
    EXPECT_EQ(s.loadState("resin/pending/user:my-grey"), R"({"normalExposureS":2.2})");
    EXPECT_TRUE(s.loadState("gone").isEmpty());
}
