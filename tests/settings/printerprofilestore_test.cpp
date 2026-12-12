#include "resintinker/settings/printerprofilestore.hpp"
#include "resintinker/settings/settingsstore.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <gtest/gtest.h>

using namespace resintinker;
using settings::PrinterProfileStore;

namespace {
void writeFile(const QString& path, const QByteArray& data)
{
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write(data);
}
} // namespace

TEST(PrinterProfileStore, BuiltinOnlyInEmptyDirectory)
{
    QTemporaryDir tmp;
    PrinterProfileStore store(tmp.path() + "/printers");
    ASSERT_EQ(store.entries().size(), core::builtinPrinters().size());
    for (const auto& e : store.entries()) {
        EXPECT_TRUE(e.builtin);
    }
    EXPECT_EQ(PrinterProfileStore::defaultId(), "builtin:anycubic-photon-mono-4k");
    ASSERT_TRUE(store.find(PrinterProfileStore::defaultId()));
    EXPECT_EQ(store.find("builtin:anycubic-photon-mono-m5s")->profile.outputFormat, "pm5s");
    EXPECT_TRUE(store.warnings().isEmpty());
}

TEST(PrinterProfileStore, DuplicateSaveReloadAndBuiltinUnchanged)
{
    QTemporaryDir tmp;
    const QString dir = tmp.path() + "/printers";
    PrinterProfileStore store(dir);
    core::PrinterProfile p = store.find(PrinterProfileStore::defaultId())->profile;
    auto created = store.create(p);
    ASSERT_TRUE(created.ok()) << created.error.toStdString();
    const auto* e = store.find(created.id);
    ASSERT_TRUE(e);
    EXPECT_EQ(e->profile.name, "Anycubic Photon Mono 4K (2)") << "name made unique";
    p = e->profile;
    p.name = "My Mono";
    p.buildHeightMm = 150;
    p.formatVersion = 515;
    ASSERT_TRUE(store.save(created.id, p).ok());
    EXPECT_FALSE(store.save(PrinterProfileStore::defaultId(), p).ok()) << "built-ins are read-only";

    PrinterProfileStore again(dir);
    const auto* reloaded = again.find(created.id);
    ASSERT_TRUE(reloaded) << "id stays stable across renames";
    EXPECT_EQ(reloaded->profile, p);
    EXPECT_EQ(again.find(PrinterProfileStore::defaultId())->profile, core::photonMono4K());
}

TEST(PrinterProfileStore, ValidationAndUniqueNames)
{
    QTemporaryDir tmp;
    PrinterProfileStore store(tmp.path());
    core::PrinterProfile a = core::photonMono4K();
    a.name = "A";
    core::PrinterProfile b = a;
    b.name = "B";
    const auto ia = store.create(a);
    const auto ib = store.create(b);
    b.name = "a"; // case-insensitive clash
    auto r = store.save(ib.id, b);
    EXPECT_FALSE(r.ok());
    ASSERT_EQ(r.fieldErrors.size(), 1u);
    EXPECT_EQ(r.fieldErrors[0].field, "name");
    b.name = "B";
    b.resolutionX = 0;
    r = store.save(ib.id, b);
    EXPECT_FALSE(r.ok());
    ASSERT_FALSE(r.fieldErrors.empty());
    EXPECT_EQ(r.fieldErrors[0].field, "resolutionX");
    ASSERT_TRUE(store.remove(ia.id).ok());
    EXPECT_EQ(store.find(ia.id), nullptr);
    EXPECT_FALSE(store.remove(PrinterProfileStore::defaultId()).ok());
}

TEST(PrinterProfileStore, BrokenFilesAreSkippedAndUnknownKeysKept)
{
    QTemporaryDir tmp;
    writeFile(tmp.path() + "/broken.json", "{ not json");
    writeFile(tmp.path() + "/other.json", R"({"kind":"resin","name":"x"})");
    writeFile(tmp.path() + "/future.json",
              R"({"format":2,"kind":"printer","name":"Future","resolution":[100,200],"screenMm":[10,20],)"
              R"("buildHeightMm":50,"outputFormat":"pwmb","plateOffsetMm":[1.5,2],"newFlag":true})");
    PrinterProfileStore store(tmp.path());
    EXPECT_EQ(store.warnings().size(), 2);
    EXPECT_TRUE(store.warnings().join(' ').contains("broken.json"));
    const auto* e = store.find("user:future");
    ASSERT_TRUE(e);
    EXPECT_EQ(e->profile.resolutionY, 200);
    core::PrinterProfile p = e->profile;
    p.notes = "edited";
    ASSERT_TRUE(store.save(e->id, p).ok());
    QFile f(tmp.path() + "/future.json");
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    const QByteArray saved = f.readAll();
    EXPECT_TRUE(saved.contains("\"plateOffsetMm\"")) << saved.toStdString();
    EXPECT_TRUE(saved.contains("\"newFlag\": true")) << saved.toStdString();
}

TEST(PrinterProfileStore, UnsupportedResinOptions)
{
    QTemporaryDir tmp;
    writeFile(tmp.path() + "/old.json",
              R"({"format":1,"kind":"printer","name":"Old","resolution":[100,200],"screenMm":[10,20],)"
              R"("buildHeightMm":50,"outputFormat":"pwma"})");
    PrinterProfileStore store(tmp.path());
    const auto* old = store.find("user:old");
    ASSERT_TRUE(old);
    EXPECT_TRUE(old->profile.unsupportedResinFields.empty()); // missing: everything supported
    const auto* builtin = store.find("builtin:anycubic-photon-mono-4k");
    ASSERT_TRUE(builtin);
    EXPECT_FALSE(builtin->profile.supportsResinField("bottomLightOffS"));
    EXPECT_TRUE(builtin->profile.supportsResinField("normalLightOffS"));
    EXPECT_EQ(builtin->profile.unsupportedResinFields.at("normalRetract2HeightMm"), "normalLiftHeightMm");
    core::PrinterProfile p = old->profile;
    p.unsupportedResinFields = {{"bottomLiftSpeedMmS", "normalLiftSpeedMmS"}, {"futureOption", ""}};
    ASSERT_TRUE(store.save(old->id, p).ok());
    PrinterProfileStore reloaded(tmp.path());
    ASSERT_TRUE(reloaded.find("user:old"));
    EXPECT_EQ(reloaded.find("user:old")->profile.unsupportedResinFields, p.unsupportedResinFields);
}

TEST(PrinterProfileStore, UnsupportedListFormatLoads)
{
    QTemporaryDir tmp;
    writeFile(tmp.path() + "/list.json",
              R"({"format":1,"kind":"printer","name":"List","resolution":[100,200],"screenMm":[10,20],)"
              R"("buildHeightMm":50,"outputFormat":"pwma","unsupportedResinFields":["bottomLightOffS"]})");
    PrinterProfileStore store(tmp.path());
    ASSERT_TRUE(store.find("user:list"));
    const auto& m = store.find("user:list")->profile.unsupportedResinFields;
    ASSERT_EQ(m.size(), 1u);
    EXPECT_EQ(m.at("bottomLightOffS"), ""); // no replacement in the list form
}

TEST(SettingsStore, CurrentPrinterRoundTrip)
{
    QTemporaryDir tmp;
    const QString file = tmp.path() + "/rf.conf";
    {
        settings::SettingsStore s(file);
        EXPECT_TRUE(s.loadCurrentPrinter().isEmpty());
        s.saveCurrentPrinter("user:my-mono");
        s.sync();
    }
    settings::SettingsStore s(file);
    EXPECT_EQ(s.loadCurrentPrinter(), "user:my-mono");
}
