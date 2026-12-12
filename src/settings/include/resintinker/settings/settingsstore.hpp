#pragma once

#include "resintinker/core/navigation.hpp"
#include "resintinker/core/placement.hpp"
#include "resintinker/core/units.hpp"
#include "resintinker/core/viewsettings.hpp"

#include <QString>
#include <memory>

class QSettings;

namespace resintinker::settings {

// Loads and saves typed settings. Invalid stored values fall back to defaults or are clamped;
// keys this version does not know are left untouched. No network access.
class SettingsStore
{
public:
    static constexpr int kSchemaVersion = 1;

    // Platform's native per-user location (Linux: ~/.config/ResinTinker/ResinTinker.conf).
    SettingsStore();
    // Explicit INI file (used by --config and tests).
    explicit SettingsStore(const QString& iniFile);
    ~SettingsStore();

    SettingsStore(const SettingsStore&) = delete;
    SettingsStore& operator=(const SettingsStore&) = delete;

    [[nodiscard]] core::SpaceMouseSettings loadSpaceMouse() const;
    [[nodiscard]] core::MouseSettings loadMouse() const;
    [[nodiscard]] core::NavigationSettings loadNavigation() const;
    [[nodiscard]] core::ModelSettings loadModels() const;
    [[nodiscard]] core::ProjectSettings loadProject() const;
    [[nodiscard]] core::ViewSettings loadView() const;
    [[nodiscard]] core::UnitSettings loadUnits() const;
    void save(const core::SpaceMouseSettings& s);
    void save(const core::MouseSettings& s);
    void save(const core::NavigationSettings& s);
    void save(const core::ModelSettings& s);
    void save(const core::ProjectSettings& s);
    void save(const core::ViewSettings& s);
    void save(const core::UnitSettings& s);
    // Id of the current printer profile (empty if never chosen).
    [[nodiscard]] QString loadCurrentPrinter() const;
    void saveCurrentPrinter(const QString& id);
    // UVtools executable set by the user (empty = find it automatically).
    [[nodiscard]] QString loadUvtoolsPath() const;
    void saveUvtoolsPath(const QString& path);
    // Small application state values (e.g. the current resin and its unsaved edits as JSON). An empty
    // value removes the key.
    [[nodiscard]] QString loadState(const QString& key) const;
    void saveState(const QString& key, const QString& value);

    void sync();
    [[nodiscard]] QString fileName() const;

private:
    void writeSchemaVersion();

    std::unique_ptr<QSettings> m_settings;
};

} // namespace resintinker::settings
