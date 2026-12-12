#include "resintinker/settings/settingsstore.hpp"

#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <gtest/gtest.h>

using namespace resintinker;
using settings::SettingsStore;

namespace {
class SettingsStoreTest : public ::testing::Test
{
protected:
    QString path() const { return m_dir.filePath(QStringLiteral("test.conf")); }

    void writeRaw(const QString& content) const
    {
        QFile f(path());
        ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(content.toUtf8());
    }

    QTemporaryDir m_dir;
};
} // namespace

TEST_F(SettingsStoreTest, MissingFileGivesDefaults)
{
    SettingsStore store(path());
    EXPECT_EQ(store.loadSpaceMouse(), core::SpaceMouseSettings{});
    EXPECT_EQ(store.loadMouse(), core::MouseSettings{});
}

TEST_F(SettingsStoreTest, RoundTrip)
{
    core::SpaceMouseSettings sm;
    sm.mode = core::SpaceMouseMode::Camera;
    sm.roll = true;
    sm.invert[core::kAxisTz] = true;
    sm.invert[core::kAxisRy] = true;
    sm.sensitivity = 2.5f;
    sm.translationSpeed = 0.5f;
    sm.rotationSpeed = 1.75f;
    sm.deadZone = 0.1f;
    core::MouseSettings m;
    m.orbitButton = core::OrbitButton::Middle;
    m.invertWheel = true;
    m.zoomToCursor = false;
    m.orbitSpeed = 3.0f;
    {
        SettingsStore store(path());
        store.save(sm);
        store.save(m);
    }
    SettingsStore store(path());
    EXPECT_EQ(store.loadSpaceMouse(), sm);
    EXPECT_EQ(store.loadMouse(), m);
    EXPECT_EQ(store.fileName(), path());
    EXPECT_EQ(QSettings(path(), QSettings::IniFormat).value(QStringLiteral("meta/schemaVersion")).toInt(),
              SettingsStore::kSchemaVersion);
}

TEST_F(SettingsStoreTest, CorruptValuesFallBackToDefaults)
{
    writeRaw(QStringLiteral("[spacemouse]\nsensitivity=abc\nmode=sideways\nroll=maybe\ndeadZone=\n"
                            "[mouse]\norbitButton=thumb\norbitSpeed=fast\nzoomToCursor=yes please\n"));
    SettingsStore store(path());
    EXPECT_EQ(store.loadSpaceMouse(), core::SpaceMouseSettings{});
    EXPECT_EQ(store.loadMouse(), core::MouseSettings{});
}

TEST_F(SettingsStoreTest, Units)
{
    {
        SettingsStore store(path());
        EXPECT_EQ(store.loadUnits(), core::UnitSettings{}); // mm, mm/s
        store.save(core::UnitSettings{core::LengthUnit::Inch, core::SpeedUnit::MmPerMinute});
        store.sync();
    }
    SettingsStore again(path());
    EXPECT_EQ(again.loadUnits().length, core::LengthUnit::Inch);
    EXPECT_EQ(again.loadUnits().speed, core::SpeedUnit::MmPerMinute);
    writeRaw(QStringLiteral("[units]\nlength=furlong\nspeed=knots\n"));
    EXPECT_EQ(SettingsStore(path()).loadUnits(), core::UnitSettings{});
}

TEST_F(SettingsStoreTest, OutOfRangeValuesAreClamped)
{
    writeRaw(QStringLiteral("[spacemouse]\ndeadZone=0.9\nsensitivity=50\nrotationSpeed=0.001\n"
                            "[mouse]\norbitSpeed=-2\n"));
    SettingsStore store(path());
    const auto sm = store.loadSpaceMouse();
    EXPECT_FLOAT_EQ(sm.deadZone, core::SpaceMouseSettings::kMaxDeadZone);
    EXPECT_FLOAT_EQ(sm.sensitivity, core::SpaceMouseSettings::kMaxFactor);
    EXPECT_FLOAT_EQ(sm.rotationSpeed, core::SpaceMouseSettings::kMinFactor);
    EXPECT_FLOAT_EQ(store.loadMouse().orbitSpeed, core::SpaceMouseSettings::kMinFactor);
}

TEST_F(SettingsStoreTest, UnknownKeysArePreserved)
{
    writeRaw(QStringLiteral("[future]\nprinterProfile=elegoo-mars-5\n[spacemouse]\nfancyNewThing=42\n"));
    {
        SettingsStore store(path());
        auto sm = store.loadSpaceMouse();
        sm.sensitivity = 2.0f;
        store.save(sm);
    }
    QSettings raw(path(), QSettings::IniFormat);
    EXPECT_EQ(raw.value(QStringLiteral("future/printerProfile")).toString(), QStringLiteral("elegoo-mars-5"));
    EXPECT_EQ(raw.value(QStringLiteral("spacemouse/fancyNewThing")).toInt(), 42);
    EXPECT_DOUBLE_EQ(raw.value(QStringLiteral("spacemouse/sensitivity")).toDouble(), 2.0);
}

TEST_F(SettingsStoreTest, EnumsAreCaseInsensitiveStrings)
{
    writeRaw(QStringLiteral("[spacemouse]\nmode=Camera\n[mouse]\norbitButton=MIDDLE\ninvertWheel=1\n"));
    SettingsStore store(path());
    EXPECT_EQ(store.loadSpaceMouse().mode, core::SpaceMouseMode::Camera);
    EXPECT_EQ(store.loadMouse().orbitButton, core::OrbitButton::Middle);
    EXPECT_TRUE(store.loadMouse().invertWheel);
}

TEST_F(SettingsStoreTest, ImportDefaultUnit)
{
    {
        SettingsStore store(path());
        EXPECT_EQ(store.loadModels().defaultUnit, core::ModelUnit::Millimeter);
        store.save(core::ModelSettings{core::ModelUnit::Inch});
    }
    SettingsStore reread(path());
    EXPECT_EQ(reread.loadModels().defaultUnit, core::ModelUnit::Inch);
}

TEST_F(SettingsStoreTest, ImportUnitParsing)
{
    writeRaw(QStringLiteral("[import]\ndefaultUnit=CM\n"));
    EXPECT_EQ(SettingsStore(path()).loadModels().defaultUnit, core::ModelUnit::Centimeter);
    writeRaw(QStringLiteral("[import]\ndefaultUnit=furlong\n"));
    EXPECT_EQ(SettingsStore(path()).loadModels().defaultUnit, core::ModelUnit::Millimeter);
}

TEST_F(SettingsStoreTest, ArrangeSpacing)
{
    {
        SettingsStore store(path());
        EXPECT_EQ(store.loadModels().arrangeSpacing, 5.0);
        core::ModelSettings m;
        m.arrangeSpacing = 12.5;
        store.save(m);
    }
    EXPECT_DOUBLE_EQ(SettingsStore(path()).loadModels().arrangeSpacing, 12.5);
    writeRaw(QStringLiteral("[models]\narrangeSpacing=900\n"));
    EXPECT_EQ(SettingsStore(path()).loadModels().arrangeSpacing, core::ModelSettings::kMaxSpacing);
    writeRaw(QStringLiteral("[models]\narrangeSpacing=wide\n"));
    EXPECT_EQ(SettingsStore(path()).loadModels().arrangeSpacing, 5.0);
}

TEST_F(SettingsStoreTest, Navigation)
{
    {
        SettingsStore store(path());
        EXPECT_EQ(store.loadNavigation(), core::NavigationSettings{});
        core::NavigationSettings n;
        n.doubleClickPivot = false;
        n.showPivot = false;
        n.closeRangeMm = 40.0f;
        store.save(n);
    }
    const auto n = SettingsStore(path()).loadNavigation();
    EXPECT_FALSE(n.doubleClickPivot);
    EXPECT_FALSE(n.showPivot);
    EXPECT_FLOAT_EQ(n.closeRangeMm, 40.0f);
    writeRaw(QStringLiteral("[navigation]\ncloseRangeMm=500\nshowPivot=maybe\n"));
    const auto c = SettingsStore(path()).loadNavigation();
    EXPECT_FLOAT_EQ(c.closeRangeMm, 100.0f);
    EXPECT_TRUE(c.showPivot);
}

TEST_F(SettingsStoreTest, View)
{
    {
        SettingsStore store(path());
        EXPECT_EQ(store.loadView(), core::ViewSettings{});
        core::ViewSettings v;
        v.setMode(core::ViewCategory::Raft, core::Visibility::Hidden);
        v.setMode(core::ViewCategory::Models, core::Visibility::Transparent);
        v.opacity = 0.5;
        v.viewCollapsed = true;
        v.overhangs = false;
        v.overhangAngle = 30;
        v.islands = false;
        v.islandMinPixels = 20;
        v.trapped = false;
        v.cursorSection = false;
        v.rightPanelCollapsed = true;
        v.supportCollapsed = {"tip", "raft"};
        v.setMode(core::ViewCategory::Holes, core::Visibility::Visible);
        store.save(v);
    }
    const auto v = SettingsStore(path()).loadView();
    EXPECT_EQ(v.mode(core::ViewCategory::Raft), core::Visibility::Hidden);
    EXPECT_EQ(v.mode(core::ViewCategory::Models), core::Visibility::Transparent);
    EXPECT_EQ(v.mode(core::ViewCategory::Tips), core::Visibility::Visible);
    EXPECT_FLOAT_EQ(v.alpha(core::ViewCategory::Models), 0.5f);
    EXPECT_FLOAT_EQ(v.alpha(core::ViewCategory::Raft), 0.0f);
    EXPECT_TRUE(v.viewCollapsed);
    EXPECT_FALSE(v.platesCollapsed);
    EXPECT_FALSE(v.overhangs);
    EXPECT_DOUBLE_EQ(v.overhangAngle, 30.0);
    EXPECT_FALSE(v.islands);
    EXPECT_EQ(v.islandMinPixels, 20);
    EXPECT_FALSE(v.trapped);
    EXPECT_FALSE(v.cursorSection);
    EXPECT_FALSE(v.leftPanelCollapsed);
    EXPECT_TRUE(v.rightPanelCollapsed);
    EXPECT_EQ(v.supportCollapsed, (std::vector<std::string>{"tip", "raft"}));
    EXPECT_EQ(v.mode(core::ViewCategory::Holes), core::Visibility::Visible);
    EXPECT_EQ(core::ViewSettings{}.mode(core::ViewCategory::Holes), core::Visibility::Transparent);
    writeRaw(QStringLiteral("[view]\nopacity=7\nstems=sideways\noverhangAngle=95\nislandMinPixels=0\n"));
    const auto c = SettingsStore(path()).loadView();
    EXPECT_DOUBLE_EQ(c.opacity, 0.9);
    EXPECT_EQ(c.mode(core::ViewCategory::Stems), core::Visibility::Visible);
    EXPECT_DOUBLE_EQ(c.overhangAngle, 80.0);
    EXPECT_EQ(c.islandMinPixels, 1);
}

TEST(SettingsStoreTools, UvtoolsPathRoundTripAndEmptyRemoves)
{
    QTemporaryDir tmp;
    const QString file = tmp.path() + "/rf.conf";
    {
        resintinker::settings::SettingsStore s(file);
        EXPECT_TRUE(s.loadUvtoolsPath().isEmpty());
        s.saveUvtoolsPath("  /opt/UVtools.AppImage ");
        s.sync();
    }
    {
        resintinker::settings::SettingsStore s(file);
        EXPECT_EQ(s.loadUvtoolsPath(), "/opt/UVtools.AppImage");
        s.saveUvtoolsPath("");
        s.sync();
    }
    QSettings raw(file, QSettings::IniFormat);
    EXPECT_FALSE(raw.contains("tools/uvtoolsPath"));
}
