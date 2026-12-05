#pragma once

#include "resinforge/core/camera.hpp"
#include "resinforge/core/mesh.hpp"
#include "resinforge/core/navigation.hpp"
#include "resinforge/core/result.hpp"
#include "resinforge/input/spacemouse.hpp"

#include <QElapsedTimer>
#include <QMatrix4x4>
#include <QQuickRhiItem>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <deque>
#include <vector>
#include <memory>

class ViewportRenderer;

// 3D viewport: owns the camera and the displayed model (GUI thread); rendering happens in
// ViewportRenderer on the Qt Quick render thread. The item only requests frames when something
// changes, so an idle scene renders nothing.
class ViewportItem : public QQuickRhiItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Viewport)

    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool hasModel READ hasModel NOTIFY modelChanged)
    Q_PROPERTY(QString modelName READ modelName NOTIFY modelChanged)
    Q_PROPERTY(qint64 triangleCount READ triangleCount NOTIFY modelChanged)
    Q_PROPERTY(double lastLoadMs READ lastLoadMs NOTIFY lastLoadMsChanged)
    Q_PROPERTY(double fps READ fps NOTIFY statsChanged)
    Q_PROPERTY(double frameTimeMs READ frameTimeMs NOTIFY statsChanged)
    Q_PROPERTY(qint64 frameCount READ frameCount NOTIFY statsChanged)
    Q_PROPERTY(QString graphicsApi READ graphicsApi NOTIFY statsChanged)
    Q_PROPERTY(bool spaceMouseConnected READ spaceMouseConnected NOTIFY spaceMouseConnectedChanged)
    Q_PROPERTY(QString printerName READ printerName CONSTANT)
    // Raw SpaceMouse deflection [tx, ty, tz, rx, ry, rz] in [-1, 1], for the preferences indicator.
    Q_PROPERTY(QVariantList spaceMouseAxes READ spaceMouseAxes NOTIFY spaceMouseAxesChanged)

public:
    explicit ViewportItem(QQuickItem* parent = nullptr);
    ~ViewportItem() override;

    bool loading() const { return m_loading; }
    bool hasModel() const { return m_mesh != nullptr; }
    QString modelName() const { return m_modelName; }
    qint64 triangleCount() const { return m_mesh ? static_cast<qint64>(m_mesh->triangleCount()) : 0; }
    double lastLoadMs() const { return m_lastLoadMs; }
    double fps() const { return m_fps; }
    double frameTimeMs() const { return m_frameTimeMs; }
    qint64 frameCount() const { return m_frameCount; }
    QString graphicsApi() const { return m_graphicsApi; }
    bool spaceMouseConnected() const;
    QString printerName() const;
    QVariantList spaceMouseAxes() const;
    // Number of model meshes handed to the renderer for upload (for tests: transforms must not upload).
    quint64 vertexUploads() const { return m_vertexUploads; }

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

protected:
    QQuickRhiItemRenderer* createRenderer() override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    friend class ViewportRenderer;

    float aspect() const;
    resinforge::core::Aabb sceneBounds() const;
    resinforge::core::Aabb fitBounds() const;
    void onLoadFinished(quint64 generation, const QString& fileName, resinforge::core::Result<resinforge::core::Mesh> result);
    void applyPick(quint64 pickId, float distance);
    void onFrameSwapped();
    void onSpaceMouseMotion(const resinforge::input::SpaceMouseState& state);
    void onSpaceMouseButton(int index, bool pressed);
    void advanceSpaceMouse();
    void stopSpaceMouse();
    void onPlacementChanged();

    // Scene (GUI thread; read by the renderer in synchronize()).
    resinforge::core::OrbitCamera m_camera;
    std::shared_ptr<const resinforge::core::Mesh> m_mesh;
    quint64 m_meshGeneration = 0;
    QString m_modelName;
    QMatrix4x4 m_modelMatrix;            // world transform of the model
    resinforge::core::Aabb m_worldBounds; // bounds of the transformed model
    bool m_outOfVolume = false;
    quint64 m_vertexUploads = 0; // written by the renderer in synchronize()

    // Loading.
    bool m_loading = false;
    quint64 m_loadGeneration = 0;
    QElapsedTimer m_loadTimer;
    bool m_awaitingFirstFrame = false;
    quint64 m_meshTakenGeneration = 0; // written by the renderer in synchronize()
    double m_lastLoadMs = 0.0;

    // Zoom-to-cursor: a pick request is answered asynchronously by the renderer.
    bool m_pickInFlight = false;
    quint64 m_pickId = 0;
    QPointF m_pickNdc;
    resinforge::core::OrbitCamera m_pickCamera;
    double m_pendingZoomSteps = 0.0;

    // Mouse.
    QPointF m_lastMousePos;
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
