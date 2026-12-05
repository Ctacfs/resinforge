#include "viewportitem.h"

#include "preferences.h"
#include "printerprofile.h"
#include "resinforge/core/navigation.hpp"
#include "resinforge/core/stl.hpp"
#include "scenecontroller.h"
#include "viewportrenderer.h"

#include <QLoggingCategory>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <algorithm>
#include <cmath>

using namespace resinforge;

Q_LOGGING_CATEGORY(lcViewport, "resinforge.viewport")

namespace {
core::MouseButton toCoreButton(Qt::MouseButton b)
{
    switch (b) {
    case Qt::LeftButton:
        return core::MouseButton::Left;
    case Qt::MiddleButton:
        return core::MouseButton::Middle;
    case Qt::RightButton:
        return core::MouseButton::Right;
    default:
        return core::MouseButton::Other;
    }
}

QString graphicsApiName(QSGRendererInterface::GraphicsApi api)
{
    switch (api) {
    case QSGRendererInterface::Vulkan:
        return QStringLiteral("Vulkan");
    case QSGRendererInterface::OpenGL:
        return QStringLiteral("OpenGL");
    case QSGRendererInterface::Direct3D11:
        return QStringLiteral("Direct3D 11");
    case QSGRendererInterface::Direct3D12:
        return QStringLiteral("Direct3D 12");
    case QSGRendererInterface::Metal:
        return QStringLiteral("Metal");
    default:
        return QStringLiteral("other");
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

    m_pivotHideTimer.setSingleShot(true);
    m_pivotHideTimer.setInterval(1000);
    connect(&m_pivotHideTimer, &QTimer::timeout, this, [this] {
        if (m_pivotVisible) {
            m_pivotVisible = false;
            emit pivotChanged();
        }
    });

    // Navigation settings: copied now and on every change (live application).
    if (Preferences* prefs = Preferences::instance()) {
        auto apply = [this, prefs] {
            m_spaceMouseSettings = prefs->spaceMouse();
            m_mouseSettings = prefs->mouse();
            m_navSettings = prefs->navigation();
            m_camera.setCloseRange(m_navSettings.closeRangeMm);
            if (!m_navSettings.showPivot && m_pivotVisible) {
                m_pivotVisible = false;
                emit pivotChanged();
            }
        };
        apply();
        connect(prefs, &Preferences::spaceMouseChanged, this, apply);
        connect(prefs, &Preferences::mouseChanged, this, apply);
        connect(prefs, &Preferences::navigationChanged, this, apply);
    }

    if (SceneController* scene = SceneController::instance()) {
        connect(scene, &SceneController::objectsChanged, this, &ViewportItem::onSceneChanged);
        connect(scene, &SceneController::selectionChanged, this, &ViewportItem::onSceneChanged);
        connect(scene, &SceneController::loadingCountChanged, this, &ViewportItem::loadingChanged);
        connect(scene, &SceneController::firstModelAdded, this, [this] {
            onSceneChanged();
            fitView();
        });
        connect(scene, &SceneController::modelLoaded, this, [this](double ms) {
            m_pendingLoadMs = ms;
            m_loadedAtNs = m_frameClock.nsecsElapsed();
            m_awaitedGeneration = m_itemsGeneration;
        });
    }

    resetView();
}

ViewportItem::~ViewportItem() = default;

bool ViewportItem::loading() const
{
    const SceneController* scene = SceneController::instance();
    return scene && scene->loadingCount() > 0;
}

qint64 ViewportItem::triangleCount() const
{
    qint64 n = 0;
    for (const RenderItem& item : m_items) {
        n += item.mesh ? static_cast<qint64>(item.mesh->triangleCount()) : 0;
    }
    return n;
}

void ViewportItem::onSceneChanged()
{
    SceneController* scene = SceneController::instance();
    const bool hadModel = hasModel();
    const qint64 triangles = triangleCount();
    m_items.clear();
    m_worldBounds = {};
    if (scene) {
        const auto& objects = scene->scene().objects();
        m_items.reserve(objects.size());
        for (const core::SceneObject& o : objects) {
            const core::WorldTransform w = scene->worldTransform(o);
            RenderItem item;
            item.id = o.id;
            item.mesh = o.mesh;
            item.model = toQMatrix(w);
            item.selected = scene->scene().isSelected(o.id);
            item.outOfVolume =
                core::volumeViolations(w.bounds, scene->scene().volume()) != core::kInsideVolume;
            m_items.push_back(std::move(item));
            if (w.bounds.valid) {
                m_worldBounds.extend({float(w.bounds.min.x), float(w.bounds.min.y), float(w.bounds.min.z)});
                m_worldBounds.extend({float(w.bounds.max.x), float(w.bounds.max.y), float(w.bounds.max.z)});
            }
        }
    }
    ++m_itemsGeneration;
    if (hadModel != hasModel() || triangles != triangleCount()) {
        emit modelChanged();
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
    box.merge(m_worldBounds);
    return box;
}

core::Aabb ViewportItem::fitBounds() const
{
    if (SceneController* scene = SceneController::instance(); scene && hasModel()) {
        const core::Boundsd b = scene->boundsOf(scene->scene().selection()); // empty selection: all
        if (b.valid) {
            core::Aabb box;
            box.extend({float(b.min.x), float(b.min.y), float(b.min.z)});
            box.extend({float(b.max.x), float(b.max.y), float(b.max.z)});
            return box;
        }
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
            m_frameSwappedConnection = connect(w, &QQuickWindow::frameSwapped, this,
                                               &ViewportItem::onFrameSwapped, Qt::QueuedConnection);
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
    if (SceneController* scene = SceneController::instance()) {
        scene->addFile(url);
    }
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
        m_pressPos = event->position();
        m_movedSincePress = false;
    }
    event->accept();
}

void ViewportItem::mouseMoveEvent(QMouseEvent* event)
{
    constexpr double kClickSlopPx = 4.0;
    if (!m_movedSincePress && QLineF(m_pressPos, event->position()).length() >= kClickSlopPx) {
        m_movedSincePress = true;
    }
    if (!m_movedSincePress) {
        event->accept(); // might still become a click: do not navigate yet
        return;
    }
    const QPointF delta = event->position() - m_lastMousePos;
    m_lastMousePos = event->position();
    const auto dx = static_cast<float>(delta.x());
    const auto dy = static_cast<float>(delta.y());

    const core::MouseAction action = core::mouseActionFor(
        toCoreButton(m_dragButton), event->modifiers() & Qt::ShiftModifier, m_mouseSettings);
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
        if (m_dragButton == Qt::LeftButton && !m_movedSincePress) {
            requestPick(event->position(), PickPurpose::Select, event->modifiers());
        }
        m_dragButton = Qt::NoButton;
    }
    event->accept();
}

void ViewportItem::mouseDoubleClickEvent(QMouseEvent* event)
{
    // Qt sends press, release, press, double-click, release: both clicks select as usual (the same model),
    // the pivot pick runs after the selection pick.
    if (event->button() == Qt::RightButton && m_navSettings.doubleClickPivot) {
        // Reset the orbit center: selected models' center, or the plate center without a selection.
        core::Vec3 center{0.0f, 0.0f, 0.0f};
        SceneController* scene = SceneController::instance();
        if (scene && scene->selectionCount() > 0) {
            const auto b = scene->boundsOf(scene->scene().selection());
            if (b.valid) {
                const auto c = b.center();
                center = {static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)};
            }
        }
        m_camera.setPivot(center);
        touchPivotMarker();
        update();
        emit pivotPickApplied(m_camera.pivot().has_value());
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && m_navSettings.doubleClickPivot && hasModel()) {
        if (m_pickInFlight) {
            m_pendingPivotPick = event->position(); // usually the selection pick of the first click
        } else {
            requestPick(event->position(), PickPurpose::Pivot, event->modifiers());
        }
    }
    event->accept();
}

void ViewportItem::touchPivotMarker()
{
    if (!m_navSettings.showPivot) {
        return;
    }
    updatePivotPos();
    m_pivotHideTimer.start();
}

void ViewportItem::updatePivotPos()
{
    const core::Vec3 p = m_camera.orbitCenter() - m_camera.eye();
    const float z = core::dot(p, m_camera.forward());
    const bool visible = m_navSettings.showPivot && z > 1e-3f;
    QPointF pos = m_pivotPos;
    if (visible) {
        const float t = std::tan(m_camera.fovY() * 0.5f);
        const float x = core::dot(p, m_camera.right()) / (z * t * aspect());
        const float y = core::dot(p, m_camera.up()) / (z * t);
        pos = {(x + 1.0) * 0.5 * width(), (1.0 - y) * 0.5 * height()};
    }
    if (visible != m_pivotVisible || pos != m_pivotPos) {
        m_pivotVisible = visible;
        m_pivotPos = pos;
        emit pivotChanged();
    }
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
        m_camera.dolly(static_cast<float>(std::pow(core::nav::kZoomPerWheelStep, m_pendingZoomSteps)));
        m_pendingZoomSteps = 0.0;
        update();
        event->accept();
        return;
    }
    requestPick(event->position(), PickPurpose::Zoom, event->modifiers());
    update();
    event->accept();
}

void ViewportItem::requestPick(QPointF itemPos, PickPurpose purpose, Qt::KeyboardModifiers modifiers)
{
    if (m_pickInFlight) {
        return; // one at a time; wheel steps accumulate in m_pendingZoomSteps meanwhile
    }
    m_pickInFlight = true;
    ++m_pickId;
    m_pickPurpose = purpose;
    m_pickModifiers = modifiers;
    m_pickNdc = {2.0 * itemPos.x() / std::max(width(), 1.0) - 1.0,
                 1.0 - 2.0 * itemPos.y() / std::max(height(), 1.0)};
    m_pickCamera = m_camera;
    update();
}

void ViewportItem::applyPick(quint64 pickId, float distance, quint64 objectId)
{
    if (!m_pickInFlight || pickId != m_pickId) {
        return;
    }
    auto runPendingPivot = [this] {
        if (m_pendingPivotPick) {
            const QPointF pos = *m_pendingPivotPick;
            m_pendingPivotPick.reset();
            requestPick(pos, PickPurpose::Pivot, Qt::NoModifier);
        }
    };
    if (m_pickPurpose == PickPurpose::Select) {
        m_pickInFlight = false;
        if (SceneController* scene = SceneController::instance()) {
            scene->selectObject(objectId, m_pickModifiers);
        }
        emit selectPickApplied(objectId);
        runPendingPivot();
        return;
    }
    if (m_pickPurpose == PickPurpose::Pivot) {
        m_pickInFlight = false;
        const bool hit = distance > 0.0f;
        if (hit) {
            const core::Ray ray = m_pickCamera.rayThroughNdc(static_cast<float>(m_pickNdc.x()),
                                                             static_cast<float>(m_pickNdc.y()), aspect());
            const core::Vec3 point = ray.origin + ray.direction * distance;
            m_camera.setPivot(point);
            qCDebug(lcViewport, "orbit center: (%.2f, %.2f, %.2f)", point.x, point.y, point.z);
            touchPivotMarker();
            update();
        }
        emit pivotPickApplied(hit);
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
    m_camera.zoomTowards(point,
                         static_cast<float>(std::pow(core::nav::kZoomPerWheelStep, m_pendingZoomSteps)));
    m_pendingZoomSteps = 0.0;
    m_pickInFlight = false;
    update();
    emit pickApplied(QString::fromLatin1(source));
    runPendingPivot();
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
                intervals.push_back(static_cast<double>(m_benchFrameTimes[i] - m_benchFrameTimes[i - 1]) /
                                    1e6);
            }
            std::sort(intervals.begin(), intervals.end());
            const double total =
                static_cast<double>(m_benchFrameTimes.back() - m_benchFrameTimes.front()) / 1e9;
            auto pct = [&](double p) {
                return intervals.empty()
                           ? 0.0
                           : intervals[std::min(
                                 intervals.size() - 1,
                                 static_cast<std::size_t>(p * static_cast<double>(intervals.size())))];
            };
            emit benchmarkFinished(
                QStringLiteral("orbit benchmark: %1 frames in %2 s = %3 FPS; frame time median "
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
    const core::Axes6 axes{
        {m_smState.tx, m_smState.ty, m_smState.tz, m_smState.rx, m_smState.ry, m_smState.rz}};
    const core::CameraDelta delta =
        core::mapSpaceMouse(axes, m_spaceMouseSettings, dt, m_camera.speedDistance());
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

    if (m_pendingLoadMs >= 0.0 && m_itemsTakenGeneration >= m_awaitedGeneration) {
        // Time to load plus the wait until this frame showed the new model.
        m_lastLoadMs =
            m_pendingLoadMs + static_cast<double>(m_frameClock.nsecsElapsed() - m_loadedAtNs) / 1e6;
        m_pendingLoadMs = -1.0;
        emit lastLoadMsChanged();
    }

    // Orbit center marker: any camera motion shows it and restarts its hide timer.
    {
        const core::Vec3 eye = m_camera.eye();
        const core::Quat q = m_camera.orientation();
        const core::Vec3 center = m_camera.orbitCenter();
        const bool moved = core::length(eye - m_lastEye) > 1e-5f ||
                           std::abs(q.w - m_lastOrientation.w) + std::abs(q.x - m_lastOrientation.x) +
                                   std::abs(q.y - m_lastOrientation.y) + std::abs(q.z - m_lastOrientation.z) >
                               1e-6f ||
                           core::length(center - m_lastOrbitCenter) > 1e-5f;
        m_lastEye = eye;
        m_lastOrientation = q;
        m_lastOrbitCenter = center;
        if (moved && m_frameCount > 1) {
            touchPivotMarker();
        } else if (m_pivotVisible) {
            updatePivotPos(); // resize etc.
        }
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
