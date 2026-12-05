#pragma once

#include "resinforge/core/camera.hpp"
#include "resinforge/core/mesh.hpp"
#include "resinforge/core/navigation.hpp"
#include "resinforge/core/result.hpp"
#include "resinforge/core/scene.hpp"
#include "resinforge/input/spacemouse.hpp"

#include <QElapsedTimer>
#include <QPointF>
#include <QTimer>
#include <QMatrix4x4>
#include <QQuickRhiItem>
#include <QUrl>

#include <optional>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <deque>
#include <vector>
#include <memory>

class ViewportRenderer;

// One model as the renderer needs it (copied in synchronize()).
struct RenderItem
{
    resinforge::core::ObjectId id = 0;
    std::shared_ptr<const resinforge::core::Mesh> mesh;
    QMatrix4x4 model;
    bool selected = false;
    bool outOfVolume = false;
};

enum class PickPurpose { Zoom, Select, Pivot };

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
    Q_PROPERTY(QString printerName READ printerName CONSTANT)
    // Raw SpaceMouse deflection [tx, ty, tz, rx, ry, rz] in [-1, 1], for the preferences indicator.
    // Orbit center marker: visible while the view moves and shortly after (if enabled), in item coordinates.
    Q_PROPERTY(bool pivotVisible READ pivotVisible NOTIFY pivotChanged)
    Q_PROPERTY(QPointF pivotPos READ pivotPos NOTIFY pivotChanged)
    Q_PROPERTY(QVariantList spaceMouseAxes READ spaceMouseAxes NOTIFY spaceMouseAxesChanged)

public:
    explicit ViewportItem(QQuickItem* parent = nullptr);
    ~ViewportItem() override;

    bool loading() const;
    bool hasModel() const { return !m_items.empty(); }
    qint64 triangleCount() const;
    bool clickSelectionAvailable() const { return m_idPickSupported; }
    double lastLoadMs() const { return m_lastLoadMs; }
    double fps() const { return m_fps; }
    double frameTimeMs() const { return m_frameTimeMs; }
    qint64 frameCount() const { return m_frameCount; }
    QString graphicsApi() const { return m_graphicsApi; }
    bool spaceMouseConnected() const;
    QString printerName() const;
    QVariantList spaceMouseAxes() const;
    bool pivotVisible() const { return m_pivotVisible; }
    QPointF pivotPos() const { return m_pivotPos; }
    // For tests.
    const resinforge::core::OrbitCamera& camera() const { return m_camera; }
    // Number of model meshes handed to the renderer for upload (for tests: transforms must not upload).
    quint64 vertexUploads() const { return m_vertexUploads; }

    // Adds a model to the scene (kept for dev options and drag & drop).
    Q_INVOKABLE void loadFile(const QUrl& url);
    Q_INVOKABLE void fitView();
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

protected:
    QQuickRhiItemRenderer* createRenderer() override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    friend class ViewportRenderer;

    float aspect() const;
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
