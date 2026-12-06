#pragma once

#include "resinforge/core/camera.hpp"
#include "resinforge/core/gizmo.hpp"
#include "resinforge/core/mesh.hpp"
#include "resinforge/core/navigation.hpp"
#include "resinforge/core/placement.hpp"
#include "resinforge/core/result.hpp"
#include "resinforge/core/scene.hpp"
#include "resinforge/core/viewsettings.hpp"
#include "resinforge/input/spacemouse.hpp"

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
    resinforge::core::ObjectId id = 0;
    std::shared_ptr<const resinforge::core::Mesh> mesh;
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
    resinforge::core::ViewCategory category = resinforge::core::ViewCategory::Models;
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
    qint64 frameCount() const { return m_frameCount; }
    QString graphicsApi() const { return m_graphicsApi; }
    bool spaceMouseConnected() const;
    // Current printer's plate (screen) size and build height.
    resinforge::core::BuildVolume plateVolume() const { return m_plateVolume; }
    QVariantList spaceMouseAxes() const;
    bool gizmoEnabled() const { return m_gizmoEnabled; }
    void setGizmoEnabled(bool on);
    QString gizmoLabel() const { return m_gizmoLabel; }
    QPointF gizmoLabelPos() const { return m_gizmoLabelPos; }
    // For tests.
    resinforge::core::GizmoMode gizmoShownMode() const { return m_gizmoShownMode; }
    resinforge::core::Vec3 gizmoCenter() const { return m_gizmoCenter; }
    resinforge::core::GizmoView gizmoView() const;
    // Slowest gizmo drag update and hit test so far (ms), for the self-test / perf notes.
    double gizmoMaxUpdateMs() const { return m_gizmoMaxUpdateMs; }
    double gizmoMaxHitMs() const { return m_gizmoMaxHitMs; }
    bool gizmoDragging() const { return m_gizmoDrag.handle != resinforge::core::GizmoHandle::None; }
    bool pivotVisible() const { return m_pivotVisible; }
    QPointF pivotPos() const { return m_pivotPos; }
    // For tests.
    const resinforge::core::OrbitCamera& camera() const { return m_camera; }
    // Number of model meshes handed to the renderer for upload (for tests: transforms must not upload).
    quint64 vertexUploads() const { return m_vertexUploads; }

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
    resinforge::core::Ray rayAt(QPointF itemPos) const;
    resinforge::core::Aabb sceneBounds() const;
    resinforge::core::Aabb fitBounds() const;
    void applyPick(quint64 pickId, float distance, quint64 objectId);
    void requestPick(QPointF itemPos, PickPurpose purpose, Qt::KeyboardModifiers modifiers);
    void onSceneChanged();
    void onFrameSwapped();
    void onSpaceMouseMotion(const resinforge::input::SpaceMouseState& state);
    void onSpaceMouseButton(int index, bool pressed);
    void advanceSpaceMouse();
    void stopSpaceMouse();
    // Shows the orbit center marker (if enabled) and restarts its hide timer; updates its position.
    void touchPivotMarker();
    void updatePivotPos();
    // Gizmo.
    void updateGizmoState();
    void startGizmoDrag(resinforge::core::GizmoHandle handle, QPointF pos,
                        resinforge::core::Vec3 grabPoint = {});
    void updateGizmoDrag(QPointF pos, Qt::KeyboardModifiers modifiers);
    void finishGizmoDrag(bool cancel);
    void setGizmoLabel(const QString& text, QPointF pos);

    // Scene (GUI thread; read by the renderer in synchronize()).
    resinforge::core::OrbitCamera m_camera;
    std::vector<RenderItem> m_items;
    quint64 m_itemsGeneration = 0;
    resinforge::core::Aabb m_worldBounds; // all models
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
    resinforge::core::OrbitCamera m_pickCamera;
    double m_pendingZoomSteps = 0.0;

    // Mouse.
    QPointF m_lastMousePos;
    QPointF m_pressPos;
    bool m_movedSincePress = false;
    Qt::MouseButton m_dragButton = Qt::NoButton;

    // SpaceMouse.
    std::unique_ptr<resinforge::input::SpaceMouseSource> m_spaceMouse;
    resinforge::input::SpaceMouseState m_smState;
    bool m_smActive = false;
    QElapsedTimer m_smClock;
    std::array<float, 6> m_smRaw{};

    // Navigation settings (copied from Preferences on change).
    resinforge::core::SpaceMouseSettings m_spaceMouseSettings;
    resinforge::core::MouseSettings m_mouseSettings;
    resinforge::core::NavigationSettings m_navSettings;
    bool m_pivotVisible = false;
    QPointF m_pivotPos;
    QTimer m_pivotHideTimer;
    std::optional<QPointF> m_pendingPivotPick; // double-click while another pick was in flight
    // Gizmo state (read by the renderer in synchronize()).
    bool m_gizmoEnabled = false;
    resinforge::core::GizmoMode m_gizmoShownMode = resinforge::core::GizmoMode::None;
    resinforge::core::Vec3 m_gizmoCenter{};
    resinforge::core::GizmoHandle m_gizmoHighlight = resinforge::core::GizmoHandle::None;
    bool m_gizmoZLocked = false;
    struct GizmoDrag
    {
        resinforge::core::GizmoHandle handle = resinforge::core::GizmoHandle::None;
        resinforge::core::Vec2f start;
        resinforge::core::Vec3 center;   // gizmo center at drag start
        resinforge::core::Vec3 grab;     // body drag: grabbed surface point
        resinforge::core::Vec3 viewAxis; // view ring: axis towards the eye at drag start
        resinforge::core::AngleUnwrapper angle;
        QPointF lastPos;
        Qt::KeyboardModifiers lastModifiers;
    } m_gizmoDrag;
    // Body drag: a press with the move gizmo waits for a pick to know if it hit the selected model.
    bool m_bodyPickPending = false;
    bool m_bodyClickPending = false; // released before the pick came back: treat as a click
    QPointF m_bodyLatestPos;
    resinforge::core::BuildVolume m_plateVolume{134.4, 84.0, 165.0};
    quint64 m_plateGeneration = 1;
    resinforge::core::ViewSettings m_viewSettings; // copied to the renderer on every sync
    double m_gizmoMaxUpdateMs = 0.0;
    double m_gizmoMaxHitMs = 0.0;
    QString m_gizmoLabel;
    QPointF m_gizmoLabelPos;
    // Camera state at the last frame, to detect motion for the marker.
    resinforge::core::Vec3 m_lastEye{};
    resinforge::core::Quat m_lastOrientation{};
    resinforge::core::Vec3 m_lastOrbitCenter{};

    // Frame statistics.
    QElapsedTimer m_frameClock;
    std::deque<qint64> m_frameTimes; // ms timestamps of recent frames
    qint64 m_frameCount = 0;
    qint64 m_lastStatsPublish = -1000;
    double m_fps = 0.0;
    double m_frameTimeMs = 0.0;
    QString m_graphicsApi;
    // Orbit benchmark.
    double m_benchSeconds = 0.0;
    QElapsedTimer m_benchClock;
    std::vector<qint64> m_benchFrameTimes;

    QMetaObject::Connection m_frameSwappedConnection;
    QMetaObject::Connection m_afterAnimatingConnection;
    QMetaObject::Connection m_activeChangedConnection;
};
