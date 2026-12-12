#pragma once

#include "resintinker/core/camera.hpp"
#include "resintinker/core/gizmo.hpp"
#include "resintinker/core/mesh.hpp"
#include "resintinker/core/navigation.hpp"
#include "resintinker/core/placement.hpp"
#include "resintinker/core/result.hpp"
#include "resintinker/core/scene.hpp"
#include "resintinker/core/support.hpp"
#include "resintinker/core/viewsettings.hpp"
#include "resintinker/input/spacemouse.hpp"

#include <QElapsedTimer>
#include <QMatrix4x4>
#include <QPointF>
#include <QQuickRhiItem>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <array>
#include <deque>
#include <memory>
#include <optional>
#include <vector>

class ViewportRenderer;

// One model as the renderer needs it (copied in synchronize()).
class SupportController;

struct RenderItem
{
    resintinker::core::ObjectId id = 0;
    std::shared_ptr<const resintinker::core::Mesh> mesh;
    QMatrix4x4 model;
    bool selected = false;
    bool outOfVolume = false;
    // Generated meshes (supports): drawn in their own colors, not counted as model uploads.
    enum Style {
        Model,
        Support,
        SupportSelected,
        SupportActive,
        SupportSteep,
        SupportInvalid,
        SupportGhost
    } style = Model;
    // View block category; overlays (the ghost tip) ignore the view settings.
    resintinker::core::ViewCategory category = resintinker::core::ViewCategory::Models;
    bool overlay = false;
};

enum class PickPurpose { Zoom, Select, Pivot, Body };

// 3D viewport: owns the camera and the displayed model (GUI thread); rendering happens in
// ViewportRenderer on the Qt Quick render thread. The item only requests frames when something
// changes, so an idle scene renders nothing.
class ViewportItem : public QQuickRhiItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Viewport)

    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool hasModel READ hasModel NOTIFY modelChanged)
    Q_PROPERTY(qint64 triangleCount READ triangleCount NOTIFY modelChanged)
    // False when the GPU cannot render the id pick target: click selection is unavailable.
    Q_PROPERTY(bool clickSelectionAvailable READ clickSelectionAvailable NOTIFY statsChanged)
    Q_PROPERTY(double lastLoadMs READ lastLoadMs NOTIFY lastLoadMsChanged)
    Q_PROPERTY(double fps READ fps NOTIFY statsChanged)
    Q_PROPERTY(double frameTimeMs READ frameTimeMs NOTIFY statsChanged)
    // GPU time of a frame (ms), 0 when the graphics API does not report it.
    Q_PROPERTY(double gpuTimeMs READ gpuTimeMs NOTIFY statsChanged)
    Q_PROPERTY(qint64 frameCount READ frameCount NOTIFY statsChanged)
    Q_PROPERTY(QString graphicsApi READ graphicsApi NOTIFY statsChanged)
    Q_PROPERTY(bool spaceMouseConnected READ spaceMouseConnected NOTIFY spaceMouseConnectedChanged)
    // Raw SpaceMouse deflection [tx, ty, tz, rx, ry, rz] in [-1, 1], for the preferences indicator.
    // Orbit center marker: visible while the view moves and shortly after (if enabled), in item coordinates.
    Q_PROPERTY(bool pivotVisible READ pivotVisible NOTIFY pivotChanged)
    Q_PROPERTY(QPointF pivotPos READ pivotPos NOTIFY pivotChanged)
    // Transform gizmo: shown only while enabled (Transform mode) and a single model is selected.
    Q_PROPERTY(bool gizmoEnabled READ gizmoEnabled WRITE setGizmoEnabled NOTIFY gizmoChanged)
    Q_PROPERTY(QString gizmoLabel READ gizmoLabel NOTIFY gizmoLabelChanged)
    Q_PROPERTY(QPointF gizmoLabelPos READ gizmoLabelPos NOTIFY gizmoLabelChanged)
    Q_PROPERTY(QVariantList spaceMouseAxes READ spaceMouseAxes NOTIFY spaceMouseAxesChanged)
    // Layer range slider: layers of `layerHeight` from 0 to the top of the scene; the view keeps
    // [clipLowLayer, clipHighLayer] (the ends: no clip). View only.
    Q_PROPERTY(double layerHeight READ layerHeight WRITE setLayerHeight NOTIFY clipChanged)
    Q_PROPERTY(int layerCount READ layerCount NOTIFY clipChanged)
    Q_PROPERTY(int clipLowLayer READ clipLowLayer NOTIFY clipChanged)
    Q_PROPERTY(int clipHighLayer READ clipHighLayer NOTIFY clipChanged)
    Q_PROPERTY(bool clipActive READ clipActive NOTIFY clipChanged)
    // Section under the cursor: label text and position (item coordinates).
    Q_PROPERTY(bool sectionVisible READ sectionVisible NOTIFY sectionChanged)
    Q_PROPERTY(QString sectionText READ sectionText NOTIFY sectionChanged)
    Q_PROPERTY(QPointF sectionPos READ sectionPos NOTIFY sectionChanged)
    // View cube: camera right, up and back vectors in world space [rx, ry, rz, ux, uy, uz, bx, by, bz].
    Q_PROPERTY(QVariantList viewBasis READ viewBasis NOTIFY viewBasisChanged)

public:
    explicit ViewportItem(QQuickItem* parent = nullptr);
    ~ViewportItem() override;

    bool loading() const;
    bool hasModel() const { return !m_items.empty(); }
    // Overhang tint is drawn (Supports mode and the View setting).
    bool overhangsShown() const;
    bool islandMarkersShown() const;
    bool trappedMarkersShown() const;
    qint64 triangleCount() const;
    bool clickSelectionAvailable() const { return m_idPickSupported; }
    double lastLoadMs() const { return m_lastLoadMs; }
    double fps() const { return m_fps; }
    double frameTimeMs() const { return m_frameTimeMs; }
    double gpuTimeMs() const { return m_gpuTimeMsPublished; }
    qint64 frameCount() const { return m_frameCount; }
    QString graphicsApi() const { return m_graphicsApi; }
    bool spaceMouseConnected() const;
    // Current printer's plate (screen) size and build height.
    resintinker::core::BuildVolume plateVolume() const { return m_plateVolume; }
    QVariantList spaceMouseAxes() const;
    bool gizmoEnabled() const { return m_gizmoEnabled; }
    void setGizmoEnabled(bool on);
    QString gizmoLabel() const { return m_gizmoLabel; }
    QPointF gizmoLabelPos() const { return m_gizmoLabelPos; }
    // For tests.
    resintinker::core::GizmoMode gizmoShownMode() const { return m_gizmoShownMode; }
    resintinker::core::Vec3 gizmoCenter() const { return m_gizmoCenter; }
    resintinker::core::GizmoView gizmoView() const;
    // Slowest gizmo drag update and hit test so far (ms), for the self-test / perf notes.
    double gizmoMaxUpdateMs() const { return m_gizmoMaxUpdateMs; }
    double gizmoMaxHitMs() const { return m_gizmoMaxHitMs; }
    bool gizmoDragging() const { return m_gizmoDrag.handle != resintinker::core::GizmoHandle::None; }
    bool pivotVisible() const { return m_pivotVisible; }
    QPointF pivotPos() const { return m_pivotPos; }
    // For tests.
    const resintinker::core::OrbitCamera& camera() const { return m_camera; }
    // Number of model meshes handed to the renderer for upload (for tests: transforms must not upload).
    quint64 vertexUploads() const { return m_vertexUploads; }

    double layerHeight() const { return m_layerHeight; }
    void setLayerHeight(double mm);
    int layerCount() const;
    int clipLowLayer() const;
    int clipHighLayer() const;
    bool clipActive() const { return m_clip.has_value(); }
    Q_INVOKABLE void setClipLayers(int low, int high);
    Q_INVOKABLE void resetClip();
    // The view clip of the viewport (null: none), for CPU picking in the controllers.
    static std::optional<resintinker::core::ZRange> viewClip();
    bool sectionVisible() const { return m_sectionVisible; }
    QString sectionText() const { return m_sectionText; }
    QPointF sectionPos() const { return m_sectionPos; }
    // For tests: area (mm²) and layer of the shown section (-1: none).
    double sectionArea() const { return m_sectionArea; }
    int sectionLayer() const { return m_sectionShownLayer; }
    QVariantList viewBasis() const;
    // View cube: turns the camera (animated) to look from the given world direction toward the orbit center.
    Q_INVOKABLE void turnView(double x, double y, double z);
    bool turning() const { return m_turnTimer.isActive(); }

    // Adds a model to the scene (kept for dev options and drag & drop).
    Q_INVOKABLE void loadFile(const QUrl& url);
    Q_INVOKABLE void fitView();
    // Camera view for project files: target, distance, orientation, optional pivot.
    Q_INVOKABLE QVariantMap cameraState() const;
    Q_INVOKABLE void setCameraState(const QVariantMap& state);
    Q_INVOKABLE void resetView();
    // Development benchmark: orbit continuously for `seconds`, then emit benchmarkFinished().
    Q_INVOKABLE void startOrbitBenchmark(double seconds);

signals:
    void loadingChanged();
    void modelChanged();
    void lastLoadMsChanged();
    void statsChanged();
    void spaceMouseConnectedChanged();
    void spaceMouseAxesChanged();
    void loadFailed(const QString& message);
    void benchmarkFinished(const QString& report);
    // Emitted after a zoom-to-cursor pick was applied; source is "model", "plate" or "target".
    void pickApplied(const QString& source);
    // Emitted after a click-selection pick; id 0 means empty space.
    void selectPickApplied(quint64 objectId);
    // Emitted after a double-click orbit-center pick; hit is false on empty space.
    void pivotPickApplied(bool hit);
    void pivotChanged();
    void gizmoChanged();
    void gizmoLabelChanged();
    void clipChanged();
    void sectionChanged();
    void viewBasisChanged();

protected:
    QQuickRhiItemRenderer* createRenderer() override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    // During a gizmo drag, Esc is taken from the whole window (whatever has keyboard focus).
    bool eventFilter(QObject* watched, QEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    friend class ViewportRenderer;

    float aspect() const;
    // World ray through an item position (Supports mode picking on the CPU).
    resintinker::core::Ray rayAt(QPointF itemPos) const;
    resintinker::core::Aabb sceneBounds() const;
    resintinker::core::Aabb fitBounds() const;
    void applyPick(quint64 pickId, float distance, quint64 objectId);
    void requestPick(QPointF itemPos, PickPurpose purpose, Qt::KeyboardModifiers modifiers);
    void onSceneChanged();
    void onFrameSwapped();
    void onSpaceMouseMotion(const resintinker::input::SpaceMouseState& state);
    void onSpaceMouseButton(int index, bool pressed);
    void advanceSpaceMouse();
    void stopSpaceMouse();
    // Shows the orbit center marker (if enabled) and restarts its hide timer; updates its position.
    void touchPivotMarker();
    void updatePivotPos();
    // Gizmo.
    void updateGizmoState();
    void startGizmoDrag(resintinker::core::GizmoHandle handle, QPointF pos,
                        resintinker::core::Vec3 grabPoint = {});
    void updateGizmoDrag(QPointF pos, Qt::KeyboardModifiers modifiers);
    void finishGizmoDrag(bool cancel);
    void setGizmoLabel(const QString& text, QPointF pos);
    // Section under the cursor.
    void updateSection(QPointF pos);
    void hideSection();
    void startSectionJob(int layer);

    // Scene (GUI thread; read by the renderer in synchronize()).
    resintinker::core::OrbitCamera m_camera;
    std::vector<RenderItem> m_items;
    quint64 m_itemsGeneration = 0;
    resintinker::core::Aabb m_worldBounds; // all models
    quint64 m_vertexUploads = 0;          // written by the renderer in synchronize()
    bool m_idPickSupported = true;        // written by the renderer in synchronize()

    // Load timing: time from the request to the first frame showing the model.
    double m_pendingLoadMs = -1.0;
    qint64 m_loadedAtNs = 0;
    quint64 m_awaitedGeneration = 0;
    quint64 m_itemsTakenGeneration = 0; // written by the renderer in synchronize()
    double m_lastLoadMs = 0.0;

    // Zoom-to-cursor: a pick request is answered asynchronously by the renderer.
    bool m_pickInFlight = false;
    quint64 m_pickId = 0;
    QPointF m_pickNdc;
    PickPurpose m_pickPurpose = PickPurpose::Zoom;
    Qt::KeyboardModifiers m_pickModifiers;
    resintinker::core::OrbitCamera m_pickCamera;
    double m_pendingZoomSteps = 0.0;

    // Mouse.
    QPointF m_lastMousePos;
    QPointF m_pressPos;
    bool m_movedSincePress = false;
    Qt::MouseButton m_dragButton = Qt::NoButton;

    // SpaceMouse.
    std::unique_ptr<resintinker::input::SpaceMouseSource> m_spaceMouse;
    resintinker::input::SpaceMouseState m_smState;
    bool m_smActive = false;
    QElapsedTimer m_smClock;
    std::array<float, 6> m_smRaw{};

    // Navigation settings (copied from Preferences on change).
    resintinker::core::SpaceMouseSettings m_spaceMouseSettings;
    resintinker::core::MouseSettings m_mouseSettings;
    resintinker::core::NavigationSettings m_navSettings;
    bool m_pivotVisible = false;
    QPointF m_pivotPos;
    QTimer m_pivotHideTimer;
    std::optional<QPointF> m_pendingPivotPick; // double-click while another pick was in flight
    // Gizmo state (read by the renderer in synchronize()).
    bool m_gizmoEnabled = false;
    resintinker::core::GizmoMode m_gizmoShownMode = resintinker::core::GizmoMode::None;
    resintinker::core::Vec3 m_gizmoCenter{};
    resintinker::core::GizmoHandle m_gizmoHighlight = resintinker::core::GizmoHandle::None;
    bool m_gizmoZLocked = false;
    struct GizmoDrag
    {
        resintinker::core::GizmoHandle handle = resintinker::core::GizmoHandle::None;
        resintinker::core::Vec2f start;
        resintinker::core::Vec3 center;   // gizmo center at drag start
        resintinker::core::Vec3 grab;     // body drag: grabbed surface point
        resintinker::core::Vec3 viewAxis; // view ring: axis towards the eye at drag start
        resintinker::core::AngleUnwrapper angle;
        QPointF lastPos;
        Qt::KeyboardModifiers lastModifiers;
    } m_gizmoDrag;
    // Body drag: a press with the move gizmo waits for a pick to know if it hit the selected model.
    bool m_bodyPickPending = false;
    bool m_bodyClickPending = false; // released before the pick came back: treat as a click
    QPointF m_bodyLatestPos;
    resintinker::core::BuildVolume m_plateVolume{134.4, 84.0, 165.0};
    quint64 m_plateGeneration = 1;
    resintinker::core::ViewSettings m_viewSettings; // copied to the renderer on every sync
    double m_gizmoMaxUpdateMs = 0.0;
    double m_gizmoMaxHitMs = 0.0;
    QString m_gizmoLabel;
    QPointF m_gizmoLabelPos;
    // Camera state at the last frame, to detect motion for the marker.
    resintinker::core::Vec3 m_lastEye{};
    resintinker::core::Quat m_lastOrientation{};
    resintinker::core::Vec3 m_lastOrbitCenter{};

    // Frame statistics.
    QElapsedTimer m_frameClock;
    std::deque<qint64> m_frameTimes; // ms timestamps of recent frames
    qint64 m_frameCount = 0;
    qint64 m_lastStatsPublish = -1000;
    double m_fps = 0.0;
    double m_frameTimeMs = 0.0;
    double m_gpuTimeMs = 0.0;          // written by the renderer in synchronize
    double m_gpuTimeMsPublished = 0.0; // with the 2 Hz statistics
    QString m_graphicsApi;
    // Orbit benchmark.
    double m_benchSeconds = 0.0;
    QElapsedTimer m_benchClock;
    std::vector<qint64> m_benchFrameTimes;

    // Layer range clip (world Z), read by the renderer in synchronize().
    double m_layerHeight = 0.05;
    double m_sceneTop = 0.0; // top of models and supports
    std::optional<resintinker::core::ZRange> m_clip;
    double m_clipLowMm = -1e30, m_clipHighMm = 1e30;
    void applyClip();
    // Section under the cursor: lines drawn by the renderer (on top), label.
    std::vector<resintinker::core::GizmoVertex> m_sectionLines;
    bool m_sectionVisible = false;
    QString m_sectionText;
    QPointF m_sectionPos;
    double m_sectionArea = 0.0;
    int m_sectionShownLayer = -1;   // layer of m_sectionLines
    int m_sectionWantedLayer = -1;  // layer under the cursor
    bool m_sectionJobRunning = false;
    quint64 m_sectionSceneGen = 0;  // bumped on scene changes
    quint64 m_sectionShownGen = 0;
    // View cube turn animation.
    QTimer m_turnTimer;
    QElapsedTimer m_turnClock;
    resintinker::core::Quat m_turnFrom, m_turnTo;

    QMetaObject::Connection m_frameSwappedConnection;
    QMetaObject::Connection m_afterAnimatingConnection;
    QMetaObject::Connection m_activeChangedConnection;
};
