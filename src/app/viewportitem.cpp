#include "viewportitem.h"

#include "preferences.h"
#include "printerprofile.h"
#include "transformcontroller.h"
#include "viewportrenderer.h"

#include "resinforge/core/navigation.hpp"
#include "resinforge/core/stl.hpp"

#include <QFileInfo>
#include <QLoggingCategory>
#include <QFutureWatcher>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>

using namespace resinforge;

Q_LOGGING_CATEGORY(lcViewport, "resinforge.viewport")

namespace {
core::MouseButton toCoreButton(Qt::MouseButton b)
{
    switch (b) {
    case Qt::LeftButton: return core::MouseButton::Left;
    case Qt::MiddleButton: return core::MouseButton::Middle;
    case Qt::RightButton: return core::MouseButton::Right;
    default: return core::MouseButton::Other;
    }
}

QString graphicsApiName(QSGRendererInterface::GraphicsApi api)
{
    switch (api) {
    case QSGRendererInterface::Vulkan: return QStringLiteral("Vulkan");
    case QSGRendererInterface::OpenGL: return QStringLiteral("OpenGL");
    case QSGRendererInterface::Direct3D11: return QStringLiteral("Direct3D 11");
    case QSGRendererInterface::Direct3D12: return QStringLiteral("Direct3D 12");
    case QSGRendererInterface::Metal: return QStringLiteral("Metal");
    default: return QStringLiteral("other");
    }
}
} // namespace

ViewportItem::ViewportItem(QQuickItem* parent) : QQuickRhiItem(parent)
{
    setSampleCount(4);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::MiddleButton | Qt::RightButton);
    setFlag(ItemIsFocusScope);
    setActiveFocusOnTab(true);
    m_frameClock.start();
    m_smClock.start();

    m_spaceMouse = input::SpaceMouseSource::create(this);
    connect(m_spaceMouse.get(), &input::SpaceMouseSource::connectedChanged, this,
            &ViewportItem::spaceMouseConnectedChanged);
    connect(m_spaceMouse.get(), &input::SpaceMouseSource::motion, this, &ViewportItem::onSpaceMouseMotion);
    connect(m_spaceMouse.get(), &input::SpaceMouseSource::button, this, &ViewportItem::onSpaceMouseButton);

    // Navigation settings: copied now and on every change (live application).
    if (Preferences* prefs = Preferences::instance()) {
        auto apply = [this, prefs] {
            m_spaceMouseSettings = prefs->spaceMouse();
            m_mouseSettings = prefs->mouse();
        };
        apply();
        connect(prefs, &Preferences::spaceMouseChanged, this, apply);
        connect(prefs, &Preferences::mouseChanged, this, apply);
    }

    if (TransformController* transform = TransformController::instance()) {
        connect(transform, &TransformController::placementChanged, this, &ViewportItem::onPlacementChanged);
    }

    resetView();
}

ViewportItem::~ViewportItem() = default;

void ViewportItem::onPlacementChanged()
{
    const TransformController* transform = TransformController::instance();
    if (!transform || !transform->hasModel()) {
        m_modelMatrix.setToIdentity();
        m_worldBounds = m_mesh ? m_mesh->bounds() : core::Aabb{};
        m_outOfVolume = false;
    } else {
        m_modelMatrix = transform->modelMatrix();
        const auto& b = transform->worldBounds();
        m_worldBounds = {};
        if (b.valid) {
            m_worldBounds.extend({float(b.min.x), float(b.min.y), float(b.min.z)});
            m_worldBounds.extend({float(b.max.x), float(b.max.y), float(b.max.z)});
        }
        m_outOfVolume = transform->outOfVolume();
    }
    update();
}

QQuickRhiItemRenderer* ViewportItem::createRenderer()
{
    return new ViewportRenderer();
}

QVariantList ViewportItem::spaceMouseAxes() const
{
    QVariantList l;
    for (float v : m_smRaw) {
        l.append(static_cast<double>(v));
    }
    return l;
}

bool ViewportItem::spaceMouseConnected() const
{
    return m_spaceMouse && m_spaceMouse->isConnected();
}

QString ViewportItem::printerName() const
{
    return QString::fromUtf8(kPhotonMono4K.name);
}

float ViewportItem::aspect() const
{
    return height() > 0 ? static_cast<float>(width() / height()) : 1.0f;
}

core::Aabb ViewportItem::sceneBounds() const
{
    core::Aabb box;
    box.extend({-kPhotonMono4K.plateWidthMm / 2, -kPhotonMono4K.plateDepthMm / 2, -1.0f});
    box.extend({kPhotonMono4K.plateWidthMm / 2, kPhotonMono4K.plateDepthMm / 2, kPhotonMono4K.buildHeightMm});
    if (m_mesh) {
        box.merge(m_worldBounds);
    }
    return box;
}

core::Aabb ViewportItem::fitBounds() const
{
    if (m_mesh && m_worldBounds.valid) {
        return m_worldBounds;
    }
    core::Aabb plate;
    plate.extend({-kPhotonMono4K.plateWidthMm / 2, -kPhotonMono4K.plateDepthMm / 2, 0.0f});
    plate.extend({kPhotonMono4K.plateWidthMm / 2, kPhotonMono4K.plateDepthMm / 2, 0.0f});
    return plate;
}

void ViewportItem::itemChange(ItemChange change, const ItemChangeData& value)
{
    if (change == ItemSceneChange) {
        disconnect(m_frameSwappedConnection);
        disconnect(m_afterAnimatingConnection);
        disconnect(m_activeChangedConnection);
        if (QQuickWindow* w = value.window) {
            // frameSwapped is emitted on the render thread; handle it on the GUI thread.
            m_frameSwappedConnection =
                connect(w, &QQuickWindow::frameSwapped, this, &ViewportItem::onFrameSwapped, Qt::QueuedConnection);
            m_afterAnimatingConnection =
                connect(w, &QQuickWindow::afterAnimating, this, &ViewportItem::advanceSpaceMouse);
            m_activeChangedConnection = connect(w, &QWindow::activeChanged, this, [this] {
                if (window() && !window()->isActive()) {
                    stopSpaceMouse();
                }
            });
        }
    }
    QQuickRhiItem::itemChange(change, value);
}

// ---------------------------------------------------------------------------------------------
// Loading

void ViewportItem::loadFile(const QUrl& url)
{
    const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
    const QString fileName = QFileInfo(path).fileName();
    if (path.isEmpty() || (!url.isLocalFile() && !url.scheme().isEmpty())) {
        emit loadFailed(tr("Cannot open %1: only local files are supported").arg(url.toString()));
        return;
    }

    const quint64 generation = ++m_loadGeneration;
    m_loadTimer.start();
    if (!m_loading) {
        m_loading = true;
        emit loadingChanged();
    }

    auto* watcher = new QFutureWatcher<core::Result<core::Mesh>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, generation, fileName] {
        onLoadFinished(generation, fileName, watcher->future().takeResult());
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run([path]() -> core::Result<core::Mesh> {
        auto result = core::readStl(path.toStdString());
        if (result.ok()) {
            result.value().placeOnPlate();
        }
        return result;
    }));
}

void ViewportItem::onLoadFinished(quint64 generation, const QString& fileName, core::Result<core::Mesh> result)
{
    if (generation != m_loadGeneration) {
        return; // superseded by a newer request
    }
    m_loading = false;
    emit loadingChanged();

    if (!result.ok()) {
        emit loadFailed(tr("Cannot open %1: %2").arg(fileName, QString::fromStdString(result.error().message)));
        return;
    }
    m_mesh = std::make_shared<const core::Mesh>(std::move(result).value());
    ++m_meshGeneration;
    if (TransformController* transform = TransformController::instance()) {
        const Preferences* prefs = Preferences::instance();
        transform->setModel(m_mesh, prefs ? prefs->import().defaultUnit : core::ModelUnit::Millimeter);
    } else {
        onPlacementChanged();
    }
    m_modelName = fileName;
    m_awaitingFirstFrame = true;
    emit modelChanged();
    fitView();
}

// ---------------------------------------------------------------------------------------------
// Camera

void ViewportItem::fitView()
{
    m_camera.fit(fitBounds(), aspect());
    update();
}

void ViewportItem::resetView()
{
    m_camera = core::OrbitCamera();
    m_camera.fit(fitBounds(), aspect());
    update();
}

void ViewportItem::mousePressEvent(QMouseEvent* event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    if (m_dragButton == Qt::NoButton) {
        m_dragButton = event->button();
        m_lastMousePos = event->position();
    }
    event->accept();
}

void ViewportItem::mouseMoveEvent(QMouseEvent* event)
{
    const QPointF delta = event->position() - m_lastMousePos;
    m_lastMousePos = event->position();
    const auto dx = static_cast<float>(delta.x());
    const auto dy = static_cast<float>(delta.y());

    const core::MouseAction action =
        core::mouseActionFor(toCoreButton(m_dragButton), event->modifiers() & Qt::ShiftModifier, m_mouseSettings);
    if (action == core::MouseAction::Orbit) {
        const float k = core::mouseOrbitRadiansPerPixel(m_mouseSettings);
        m_camera.orbit(-dx * k, -dy * k);
    } else if (action == core::MouseAction::Pan) {
        const float wpp = m_camera.worldPerPixelAtTarget(static_cast<float>(height()));
        m_camera.pan(-dx * wpp, dy * wpp);
    }
    update();
    event->accept();
}

void ViewportItem::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == m_dragButton) {
        m_dragButton = Qt::NoButton;
    }
    event->accept();
}

void ViewportItem::wheelEvent(QWheelEvent* event)
{
    const double steps = core::wheelSteps(event->angleDelta().y(), m_mouseSettings);
    if (steps == 0.0) {
        event->ignore();
        return;
    }
    m_pendingZoomSteps += steps;
    if (!m_mouseSettings.zoomToCursor) {
        // Zoom towards the center of the view: no pick needed.
        m_camera.zoomTowards(m_camera.target(),
                             static_cast<float>(std::pow(core::nav::kZoomPerWheelStep, m_pendingZoomSteps)));
        m_pendingZoomSteps = 0.0;
        update();
        event->accept();
        return;
    }
    if (!m_pickInFlight) {
        m_pickInFlight = true;
        ++m_pickId;
        const QPointF p = event->position();
        m_pickNdc = {2.0 * p.x() / std::max(width(), 1.0) - 1.0, 1.0 - 2.0 * p.y() / std::max(height(), 1.0)};
        m_pickCamera = m_camera;
    }
    update();
    event->accept();
}

void ViewportItem::applyPick(quint64 pickId, float distance)
{
    if (!m_pickInFlight || pickId != m_pickId) {
        return;
    }
    const core::Ray ray = m_pickCamera.rayThroughNdc(static_cast<float>(m_pickNdc.x()),
                                                     static_cast<float>(m_pickNdc.y()), aspect());
    core::Vec3 point = m_camera.target();
    const char* source = "target";
    if (distance > 0.0f) {
        point = ray.origin + ray.direction * distance;
        source = "model";
    } else if (auto hit = core::intersectPlaneZ(ray)) {
        point = *hit;
        source = "plate";
    }
    qCDebug(lcViewport, "zoom-to-cursor: ndc (%.3f, %.3f) -> %s point (%.2f, %.2f, %.2f), distance %.2f mm",
            m_pickNdc.x(), m_pickNdc.y(), source, point.x, point.y, point.z, double(distance));
    m_camera.zoomTowards(point, static_cast<float>(std::pow(core::nav::kZoomPerWheelStep, m_pendingZoomSteps)));
    m_pendingZoomSteps = 0.0;
    m_pickInFlight = false;
    update();
    emit pickApplied(QString::fromLatin1(source));
}

// ---------------------------------------------------------------------------------------------
// SpaceMouse

void ViewportItem::onSpaceMouseMotion(const input::SpaceMouseState& state)
{
    m_smRaw = {state.tx, state.ty, state.tz, state.rx, state.ry, state.rz};
    emit spaceMouseAxesChanged();
    if (!window() || !window()->isActive()) {
        stopSpaceMouse();
        return;
    }
    m_smState = state;
    if (!m_smActive) {
        m_smActive = true;
        m_smClock.restart();
    }
    update();
}

void ViewportItem::onSpaceMouseButton(int index, bool pressed)
{
    if (!pressed || !window() || !window()->isActive()) {
        return;
    }
    if (index == 0) {
        fitView();
    } else if (index == 1) {
        resetView();
    }
}

void ViewportItem::stopSpaceMouse()
{
    m_smState = {};
    m_smActive = false;
}

void ViewportItem::startOrbitBenchmark(double seconds)
{
    m_benchSeconds = seconds;
    m_benchFrameTimes.clear();
    m_benchClock.start();
    update();
}

void ViewportItem::advanceSpaceMouse()
{
    if (m_benchSeconds > 0.0) {
        if (static_cast<double>(m_benchClock.elapsed()) < m_benchSeconds * 1000.0) {
            m_camera.orbit(0.02f, 0.0f);
            update();
        } else {
            m_benchSeconds = 0.0;
            std::vector<double> intervals;
            for (std::size_t i = 1; i < m_benchFrameTimes.size(); ++i) {
                intervals.push_back(static_cast<double>(m_benchFrameTimes[i] - m_benchFrameTimes[i - 1]) / 1e6);
            }
            std::sort(intervals.begin(), intervals.end());
            const double total = static_cast<double>(m_benchFrameTimes.back() - m_benchFrameTimes.front()) / 1e9;
            auto pct = [&](double p) {
                return intervals.empty() ? 0.0 : intervals[std::min(intervals.size() - 1, static_cast<std::size_t>(p * static_cast<double>(intervals.size())))];
            };
            emit benchmarkFinished(QStringLiteral("orbit benchmark: %1 frames in %2 s = %3 FPS; frame time median "
                                                  "%4 ms, p95 %5 ms, p99 %6 ms, max %7 ms; %8 triangles, %9")
                                       .arg(intervals.size())
                                       .arg(total, 0, 'f', 2)
                                       .arg(total > 0 ? double(intervals.size()) / total : 0.0, 0, 'f', 1)
                                       .arg(pct(0.5), 0, 'f', 2)
                                       .arg(pct(0.95), 0, 'f', 2)
                                       .arg(pct(0.99), 0, 'f', 2)
                                       .arg(intervals.empty() ? 0.0 : intervals.back(), 0, 'f', 2)
                                       .arg(triangleCount())
                                       .arg(m_graphicsApi));
        }
        return;
    }
    if (!m_smActive) {
        return;
    }
    const float dt = std::clamp(static_cast<float>(m_smClock.restart()) / 1000.0f, 0.0f, 0.05f);
    const core::Axes6 axes{{m_smState.tx, m_smState.ty, m_smState.tz, m_smState.rx, m_smState.ry, m_smState.rz}};
    const core::CameraDelta delta = core::mapSpaceMouse(axes, m_spaceMouseSettings, dt, m_camera.distance());
    if (delta.isZero()) {
        m_smActive = false; // cap released (or inside the dead zone): stop requesting frames
        return;
    }
    if (m_spaceMouseSettings.roll) {
        // Free 6-DoF rotation around the camera's own axes (no horizon lock, no pole limit).
        m_camera.rotateLocal(delta.pitch, delta.yaw, delta.roll);
    } else {
        m_camera.orbit(delta.yaw, delta.pitch);
    }
    m_camera.pan(delta.panX, delta.panY);
    m_camera.dolly(delta.zoomFactor);
    update();
}

// ---------------------------------------------------------------------------------------------
// Statistics

void ViewportItem::onFrameSwapped()
{
    const qint64 now = m_frameClock.elapsed();
    ++m_frameCount;
    if (m_benchSeconds > 0.0) {
        m_benchFrameTimes.push_back(m_frameClock.nsecsElapsed());
    }
    m_frameTimes.push_back(now);
    while (!m_frameTimes.empty() && now - m_frameTimes.front() > 1000) {
        m_frameTimes.pop_front();
    }

    if (m_awaitingFirstFrame && m_meshTakenGeneration == m_meshGeneration) {
        m_awaitingFirstFrame = false;
        m_lastLoadMs = static_cast<double>(m_loadTimer.nsecsElapsed()) / 1e6;
        emit lastLoadMsChanged();
    }

    if (m_graphicsApi.isEmpty() && window() && window()->rendererInterface()) {
        m_graphicsApi = graphicsApiName(window()->rendererInterface()->graphicsApi());
    }

    // Publishing changes the overlay text, which itself costs a frame, so throttle to 2 Hz.
    // When idle, no frames arrive and nothing is published, so the scene stays still.
    if (now - m_lastStatsPublish >= 500) {
        m_lastStatsPublish = now;
        m_fps = static_cast<double>(m_frameTimes.size());
        double sum = 0.0;
        int n = 0;
        for (std::size_t i = 1; i < m_frameTimes.size(); ++i) {
            const auto dtMs = static_cast<double>(m_frameTimes[i] - m_frameTimes[i - 1]);
            if (dtMs < 250.0) { // ignore idle gaps
                sum += dtMs;
                ++n;
            }
        }
        m_frameTimeMs = n > 0 ? sum / n : 0.0;
        emit statsChanged();
    }
}
