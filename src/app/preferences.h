#pragma once

#include "resinforge/core/navigation.hpp"
#include "resinforge/core/viewsettings.hpp"
#include "resinforge/settings/settingsstore.hpp"

#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <memory>

class QQmlEngine;
class QJSEngine;

// User preferences exposed to QML (singleton `Preferences`). Changes take effect at once (preview
// in the viewport) but are saved only by apply(); revert() returns to the last applied values.
// Lives on the GUI thread.
class Preferences : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // SpaceMouse
    Q_PROPERTY(bool smCameraMode READ smCameraMode WRITE setSmCameraMode NOTIFY spaceMouseChanged)
    Q_PROPERTY(bool smRoll READ smRoll WRITE setSmRoll NOTIFY spaceMouseChanged)
    Q_PROPERTY(bool smInvertTx READ smInvertTx WRITE setSmInvertTx NOTIFY spaceMouseChanged)
    Q_PROPERTY(bool smInvertTy READ smInvertTy WRITE setSmInvertTy NOTIFY spaceMouseChanged)
    Q_PROPERTY(bool smInvertTz READ smInvertTz WRITE setSmInvertTz NOTIFY spaceMouseChanged)
    Q_PROPERTY(bool smInvertRx READ smInvertRx WRITE setSmInvertRx NOTIFY spaceMouseChanged)
    Q_PROPERTY(bool smInvertRy READ smInvertRy WRITE setSmInvertRy NOTIFY spaceMouseChanged)
    Q_PROPERTY(bool smInvertRz READ smInvertRz WRITE setSmInvertRz NOTIFY spaceMouseChanged)
    Q_PROPERTY(double smSensitivity READ smSensitivity WRITE setSmSensitivity NOTIFY spaceMouseChanged)
    Q_PROPERTY(double smTranslationSpeed READ smTranslationSpeed WRITE setSmTranslationSpeed NOTIFY
                   spaceMouseChanged)
    Q_PROPERTY(double smRotationSpeed READ smRotationSpeed WRITE setSmRotationSpeed NOTIFY spaceMouseChanged)
    Q_PROPERTY(double smDeadZone READ smDeadZone WRITE setSmDeadZone NOTIFY spaceMouseChanged)
    // Navigation (mouse and SpaceMouse)
    Q_PROPERTY(bool navDoubleClickPivot READ navDoubleClickPivot WRITE setNavDoubleClickPivot NOTIFY
                   navigationChanged)
    Q_PROPERTY(bool navShowPivot READ navShowPivot WRITE setNavShowPivot NOTIFY navigationChanged)
    Q_PROPERTY(double navCloseRange READ navCloseRange WRITE setNavCloseRange NOTIFY navigationChanged)
    Q_PROPERTY(double minCloseRange READ minCloseRange CONSTANT)
    Q_PROPERTY(double maxCloseRange READ maxCloseRange CONSTANT)
    // Mouse
    Q_PROPERTY(bool mouseOrbitMiddle READ mouseOrbitMiddle WRITE setMouseOrbitMiddle NOTIFY mouseChanged)
    Q_PROPERTY(bool mouseInvertWheel READ mouseInvertWheel WRITE setMouseInvertWheel NOTIFY mouseChanged)
    Q_PROPERTY(bool mouseZoomToCursor READ mouseZoomToCursor WRITE setMouseZoomToCursor NOTIFY mouseChanged)
    Q_PROPERTY(double mouseOrbitSpeed READ mouseOrbitSpeed WRITE setMouseOrbitSpeed NOTIFY mouseChanged)
    // Import: 0 = mm, 1 = cm, 2 = inch (core::ModelUnit order)
    Q_PROPERTY(int importDefaultUnit READ importDefaultUnit WRITE setImportDefaultUnit NOTIFY modelsChanged)
    Q_PROPERTY(double modelSpacing READ modelSpacing WRITE setModelSpacing NOTIFY modelsChanged)
    // Display units (stored values stay mm and mm/s): 0 = mm, 1 = inch; 0 = mm/s, 1 = mm/min.
    Q_PROPERTY(int lengthUnit READ lengthUnit WRITE setLengthUnit NOTIFY unitsChanged)
    Q_PROPERTY(int speedUnit READ speedUnit WRITE setSpeedUnit NOTIFY unitsChanged)
    Q_PROPERTY(QString lengthLabel READ lengthLabel NOTIFY unitsChanged)
    Q_PROPERTY(QString areaLabel READ areaLabel NOTIFY unitsChanged)
    Q_PROPERTY(QString speedLabel READ speedLabel NOTIFY unitsChanged)
    Q_PROPERTY(double maxModelSpacing READ maxModelSpacing CONSTANT)
    // External tools: the UVtools executable set by the user ("" = automatic) and the one that will be used.
    Q_PROPERTY(QString uvtoolsPath READ uvtoolsPath WRITE setUvtoolsPath NOTIFY toolsChanged)
    Q_PROPERTY(QString uvtoolsFound READ uvtoolsFound NOTIFY toolsChanged)
    Q_PROPERTY(bool projectAutosave READ projectAutosave WRITE setProjectAutosave NOTIFY projectChanged)
    Q_PROPERTY(int projectAutosaveMinutes READ projectAutosaveMinutes WRITE setProjectAutosaveMinutes NOTIFY
                   projectChanged)
    // Limits for the UI.
    Q_PROPERTY(double minFactor READ minFactor CONSTANT)
    Q_PROPERTY(double maxFactor READ maxFactor CONSTANT)
    Q_PROPERTY(double maxDeadZone READ maxDeadZone CONSTANT)
    Q_PROPERTY(QString fileName READ fileName CONSTANT)
    // View block (display only; applied and saved immediately, not part of OK/Cancel). Modes per category
    // (models, plate, raft, stems, tips): 0 visible, 1 semi-transparent, 2 hidden.
    Q_PROPERTY(QVariantList viewModes READ viewModes NOTIFY viewChanged)
    Q_PROPERTY(double viewOpacity READ viewOpacity WRITE setViewOpacity NOTIFY viewChanged)
    Q_PROPERTY(bool viewCollapsed READ viewCollapsed WRITE setViewCollapsed NOTIFY viewChanged)
    // Side panels collapsed to a tab: left = mode panel, right = common panel.
    Q_PROPERTY(bool leftPanelCollapsed READ leftPanelCollapsed WRITE setLeftPanelCollapsed NOTIFY viewChanged)
    Q_PROPERTY(bool rightPanelCollapsed READ rightPanelCollapsed WRITE setRightPanelCollapsed NOTIFY viewChanged)
    Q_PROPERTY(bool platesCollapsed READ platesCollapsed WRITE setPlatesCollapsed NOTIFY viewChanged)
    Q_PROPERTY(bool viewOverhangs READ viewOverhangs WRITE setViewOverhangs NOTIFY viewChanged)
    Q_PROPERTY(double viewOverhangAngle READ viewOverhangAngle WRITE setViewOverhangAngle NOTIFY viewChanged)
    Q_PROPERTY(bool viewIslands READ viewIslands WRITE setViewIslands NOTIFY viewChanged)
    Q_PROPERTY(bool viewTrapped READ viewTrapped WRITE setViewTrapped NOTIFY viewChanged)
    Q_PROPERTY(bool viewCursorSection READ viewCursorSection WRITE setViewCursorSection NOTIFY viewChanged)
    Q_PROPERTY(
        int viewIslandMinPixels READ viewIslandMinPixels WRITE setViewIslandMinPixels NOTIFY viewChanged)
    // True when the current values differ from the last applied (saved) ones.
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)

public:
    explicit Preferences(std::unique_ptr<resinforge::settings::SettingsStore> store,
                         QObject* parent = nullptr);
    // Current printer profile id (application state, saved immediately; not part of OK/Cancel).
    QString currentPrinter() const;
    void saveCurrentPrinter(const QString& id);
    QString loadState(const QString& key) const;
    void saveState(const QString& key, const QString& value); // empty removes; synced immediately
    ~Preferences() override;

    // The application-wide instance (null before main() created it, e.g. in unit tests).
    static Preferences* instance();
    static Preferences* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    const resinforge::core::SpaceMouseSettings& spaceMouse() const { return m_sm; }
    const resinforge::core::MouseSettings& mouse() const { return m_mouse; }
    const resinforge::core::NavigationSettings& navigation() const { return m_nav; }
    bool navDoubleClickPivot() const { return m_nav.doubleClickPivot; }
    bool navShowPivot() const { return m_nav.showPivot; }
    double navCloseRange() const { return m_nav.closeRangeMm; }
    static double minCloseRange() { return resinforge::core::NavigationSettings::kMinCloseRange; }
    static double maxCloseRange() { return resinforge::core::NavigationSettings::kMaxCloseRange; }
    void setNavDoubleClickPivot(bool v);
    void setNavShowPivot(bool v);
    void setNavCloseRange(double v);
    const resinforge::core::ViewSettings& view() const { return m_view; }
    QVariantList viewModes() const;
    double viewOpacity() const { return m_view.opacity; }
    bool viewCollapsed() const { return m_view.viewCollapsed; }
    bool platesCollapsed() const { return m_view.platesCollapsed; }
    bool leftPanelCollapsed() const { return m_view.leftPanelCollapsed; }
    bool rightPanelCollapsed() const { return m_view.rightPanelCollapsed; }
    void setLeftPanelCollapsed(bool v);
    void setRightPanelCollapsed(bool v);
    Q_INVOKABLE void setViewMode(int category, int mode);
    void setViewOpacity(double v);
    void setViewCollapsed(bool v);
    void setPlatesCollapsed(bool v);
    // Supports panel sections (kept between runs).
    Q_INVOKABLE bool supportSectionCollapsed(const QString& id) const;
    Q_INVOKABLE void setSupportSectionCollapsed(const QString& id, bool collapsed);
    bool viewOverhangs() const { return m_view.overhangs; }
    double viewOverhangAngle() const { return m_view.overhangAngle; }
    bool viewIslands() const { return m_view.islands; }
    bool viewTrapped() const { return m_view.trapped; }
    bool viewCursorSection() const { return m_view.cursorSection; }
    void setViewCursorSection(bool v);
    int viewIslandMinPixels() const { return m_view.islandMinPixels; }
    void setViewOverhangs(bool v);
    void setViewOverhangAngle(double v);
    void setViewIslands(bool v);
    void setViewTrapped(bool v);
    void setViewIslandMinPixels(int v);
    const resinforge::core::ModelSettings& models() const { return m_models; }
    const resinforge::core::ProjectSettings& project() const { return m_project; }
    bool projectAutosave() const { return m_project.autosave; }
    int projectAutosaveMinutes() const { return m_project.autosaveMinutes; }
    void setProjectAutosave(bool v);
    void setProjectAutosaveMinutes(int v);

    bool smCameraMode() const { return m_sm.mode == resinforge::core::SpaceMouseMode::Camera; }
    bool smRoll() const { return m_sm.roll; }
    bool smInvertTx() const { return m_sm.invert[resinforge::core::kAxisTx]; }
    bool smInvertTy() const { return m_sm.invert[resinforge::core::kAxisTy]; }
    bool smInvertTz() const { return m_sm.invert[resinforge::core::kAxisTz]; }
    bool smInvertRx() const { return m_sm.invert[resinforge::core::kAxisRx]; }
    bool smInvertRy() const { return m_sm.invert[resinforge::core::kAxisRy]; }
    bool smInvertRz() const { return m_sm.invert[resinforge::core::kAxisRz]; }
    double smSensitivity() const { return m_sm.sensitivity; }
    double smTranslationSpeed() const { return m_sm.translationSpeed; }
    double smRotationSpeed() const { return m_sm.rotationSpeed; }
    double smDeadZone() const { return m_sm.deadZone; }
    bool mouseOrbitMiddle() const { return m_mouse.orbitButton == resinforge::core::OrbitButton::Middle; }
    bool mouseInvertWheel() const { return m_mouse.invertWheel; }
    bool mouseZoomToCursor() const { return m_mouse.zoomToCursor; }
    double mouseOrbitSpeed() const { return m_mouse.orbitSpeed; }
    int importDefaultUnit() const { return static_cast<int>(m_models.defaultUnit); }
    double modelSpacing() const { return m_models.arrangeSpacing; }
    int lengthUnit() const { return static_cast<int>(m_units.length); }
    int speedUnit() const { return static_cast<int>(m_units.speed); }
    QString lengthLabel() const;
    QString areaLabel() const;
    QString speedLabel() const;
    void setLengthUnit(int v);
    void setSpeedUnit(int v);
    // Display <-> stored conversions for QML (lengths in mm, areas in mm², speeds in mm/s).
    Q_INVOKABLE double showLength(double mm) const;
    Q_INVOKABLE double typedLength(double v) const;
    Q_INVOKABLE double showArea(double mm2) const;
    Q_INVOKABLE double showSpeed(double mmS) const;
    Q_INVOKABLE double typedSpeed(double v) const;
    Q_INVOKABLE int lengthDecimals(int mmDecimals) const;
    Q_INVOKABLE double lengthStep(double mmStep) const;
    Q_INVOKABLE int speedDecimals(int mmSDecimals) const;
    Q_INVOKABLE double speedStep(double mmSStep) const;
    Q_INVOKABLE double rulerStep(double pixelsPerUnit, double minPixels) const;
    // A length with its unit, e.g. "1.250 in" (decimals given for mm).
    Q_INVOKABLE QString formatLength(double mm, int mmDecimals) const;
    Q_INVOKABLE QString formatArea(double mm2, int mmDecimals) const;
    // Static helpers for C++ callers: the current instance's units, or mm when there is none (tests, tools).
    static QString lengthText(double mm, int mmDecimals);
    static QString areaText(double mm2, int mmDecimals);
    const resinforge::core::UnitSettings& units() const { return m_units; }
    static double maxModelSpacing() { return resinforge::core::ModelSettings::kMaxSpacing; }
    static double minFactor() { return resinforge::core::SpaceMouseSettings::kMinFactor; }
    static double maxFactor() { return resinforge::core::SpaceMouseSettings::kMaxFactor; }
    static double maxDeadZone() { return resinforge::core::SpaceMouseSettings::kMaxDeadZone; }
    QString fileName() const;
    bool dirty() const
    {
        return m_sm != m_appliedSm || m_mouse != m_appliedMouse || m_models != m_appliedModels ||
               m_nav != m_appliedNav || m_project != m_appliedProject || m_units != m_appliedUnits ||
               m_uvtoolsPath != m_appliedUvtoolsPath;
    }
    QString uvtoolsPath() const { return m_uvtoolsPath; }
    void setUvtoolsPath(const QString& path);
    // The UVtools executable to start ("" when not found); found again on each call.
    QString uvtoolsFound() const;
    // Starts UVtools without a file; returns "" or the reason it could not start.
    Q_INVOKABLE QString testUvtools() const;
    // Sets the UVtools path from a file dialog's URL.
    Q_INVOKABLE void setUvtoolsUrl(const QUrl& url) { setUvtoolsPath(url.toLocalFile()); }

    void setSmCameraMode(bool v);
    void setSmRoll(bool v);
    void setSmInvertTx(bool v) { setSmInvert(resinforge::core::kAxisTx, v); }
    void setSmInvertTy(bool v) { setSmInvert(resinforge::core::kAxisTy, v); }
    void setSmInvertTz(bool v) { setSmInvert(resinforge::core::kAxisTz, v); }
    void setSmInvertRx(bool v) { setSmInvert(resinforge::core::kAxisRx, v); }
    void setSmInvertRy(bool v) { setSmInvert(resinforge::core::kAxisRy, v); }
    void setSmInvertRz(bool v) { setSmInvert(resinforge::core::kAxisRz, v); }
    void setSmSensitivity(double v);
    void setSmTranslationSpeed(double v);
    void setSmRotationSpeed(double v);
    void setSmDeadZone(double v);
    void setMouseOrbitMiddle(bool v);
    void setMouseInvertWheel(bool v);
    void setMouseZoomToCursor(bool v);
    void setMouseOrbitSpeed(double v);
    void setImportDefaultUnit(int v);
    void setModelSpacing(double v);

    // section: "navigation", "spacemouse", "mouse", "models", "units", "project" or "tools". Like any edit, it needs apply() to
    // be saved.
    Q_INVOKABLE void restoreDefaults(const QString& section);
    // Saves the current values.
    Q_INVOKABLE void apply();
    // Discards unsaved changes.
    Q_INVOKABLE void revert();
    Q_INVOKABLE void sync();
    // Changes and saves only the arrange spacing (used by the field next to "Arrange"); other unsaved
    // edits in the Preferences window stay unsaved.
    Q_INVOKABLE void saveModelSpacing(double mm);

signals:
    void spaceMouseChanged();
    void mouseChanged();
    void navigationChanged();
    void modelsChanged();
    void unitsChanged();
    void projectChanged();
    void viewChanged();
    void dirtyChanged();
    void toolsChanged();

private:
    void setSmInvert(std::size_t axis, bool v);
    void updateSpaceMouse(resinforge::core::SpaceMouseSettings next);
    void updateMouse(resinforge::core::MouseSettings next);
    void updateNavigation(resinforge::core::NavigationSettings next);
    void updateModels(resinforge::core::ModelSettings next);
    void updateUnits(resinforge::core::UnitSettings next);
    void updateProject(resinforge::core::ProjectSettings next);
    void updateView(resinforge::core::ViewSettings next);

    std::unique_ptr<resinforge::settings::SettingsStore> m_store;
    resinforge::core::SpaceMouseSettings m_sm;
    resinforge::core::MouseSettings m_mouse;
    resinforge::core::SpaceMouseSettings m_appliedSm;
    resinforge::core::MouseSettings m_appliedMouse;
    resinforge::core::ModelSettings m_models;
    resinforge::core::ModelSettings m_appliedModels;
    resinforge::core::UnitSettings m_units;
    resinforge::core::UnitSettings m_appliedUnits;
    resinforge::core::NavigationSettings m_nav;
    resinforge::core::NavigationSettings m_appliedNav;
    resinforge::core::ProjectSettings m_project;
    resinforge::core::ProjectSettings m_appliedProject;
    resinforge::core::ViewSettings m_view;
    QString m_uvtoolsPath;
    QString m_appliedUvtoolsPath;
};
