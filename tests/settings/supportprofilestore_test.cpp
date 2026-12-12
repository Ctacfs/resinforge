#include "resintinker/settings/supportprofilestore.hpp"

#include <QTemporaryDir>
#include <gtest/gtest.h>

using namespace resintinker;
using settings::SupportProfileStore;

TEST(SupportProfileStore, BuiltinsExportImportAndValidation)
{
    QTemporaryDir tmp;
    SupportProfileStore store(SupportProfileStore::directoryIn(tmp.path()));
    ASSERT_EQ(store.entries().size(), 3u);
    EXPECT_EQ(SupportProfileStore::defaultId(), QStringLiteral("builtin:medium"));
    const auto* light = store.find(QStringLiteral("builtin:light"));
    ASSERT_TRUE(light);
    EXPECT_DOUBLE_EQ(light->profile.params.contactDiameter, 0.25);
    EXPECT_DOUBLE_EQ(light->profile.params.stemDiameter, 0.8);

    core::SupportProfile p = light->profile;
    p.name = "My minis";
    p.params.tipLength = 1.6;
    const auto created = store.create(p);
    ASSERT_TRUE(created.ok()) << created.error.toStdString();

    // Export = the profile JSON; import on "another computer" = a new user profile with the same values.
    const QByteArray json = SupportProfileStore::toJson(store.find(created.id)->profile);
    QTemporaryDir other;
    SupportProfileStore store2(SupportProfileStore::directoryIn(other.path()));
    core::SupportProfile imported;
    QString error;
    ASSERT_TRUE(SupportProfileStore::fromJson(json, imported, &error)) << error.toStdString();
    const auto r = store2.create(imported);
    ASSERT_TRUE(r.ok());
    EXPECT_EQ(store2.find(r.id)->profile.params, p.params);
    EXPECT_EQ(store2.find(r.id)->profile.name, "My minis");

    p.params.baseDiameter = 0.5; // smaller than the stem
    EXPECT_FALSE(store.save(created.id, p).ok());
    core::SupportProfile wrongKind;
    EXPECT_FALSE(SupportProfileStore::fromJson(QByteArray("{\"format\":1,\"kind\":\"resin\",\"name\":\"x\"}"),
                                               wrongKind, &error));
}

TEST(SupportProfileStore, MissingTreeFieldsGetMediumValues)
{
    // A profile exported before branch diameter and maximum angle existed.
    const QByteArray json("{\"format\":1,\"kind\":\"support\",\"name\":\"Old\",\"contactDiameter\":0.3,"
                          "\"stemDiameter\":0.9,\"baseDiameter\":2.5}");
    core::SupportProfile p;
    QString error;
    ASSERT_TRUE(SupportProfileStore::fromJson(json, p, &error)) << error.toStdString();
    EXPECT_DOUBLE_EQ(p.params.stemDiameter, 0.9);
    EXPECT_DOUBLE_EQ(p.params.branchDiameter, core::mediumSupports().params.branchDiameter);
    EXPECT_DOUBLE_EQ(p.params.maxBranchAngle, core::mediumSupports().params.maxBranchAngle);
    // Round trip keeps the new fields.
    p.params.branchDiameter = 0.55;
    p.params.maxBranchAngle = 35;
    core::SupportProfile back;
    ASSERT_TRUE(SupportProfileStore::fromJson(SupportProfileStore::toJson(p), back, &error));
    EXPECT_EQ(back.params, p.params);
}
