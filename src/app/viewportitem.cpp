#include "viewportitem.h"

#include "hollowcontroller.h"
#include "islandcontroller.h"
#include "preferences.h"
#include "slicecontroller.h"
#include "printercontroller.h"
#include "resintinker/core/navigation.hpp"
#include "resintinker/core/stl.hpp"
#include "scenecontroller.h"
#include "supportcontroller.h"
#include "transformcontroller.h"
#include "viewportrenderer.h"

#include "resintinker/core/contours.hpp"

#include <QKeyEvent>
#include <QtConcurrent/QtConcurrentRun>
#include <QLoggingCategory>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <algorithm>
#include <cmath>

using namespace resintinker;

namespace {
ViewportItem* s_viewport = nullptr; // the (single) viewport, for viewClip()
constexpr double kNoClip = 1e30;
} // namespace

Q_LOGGING_CATEGORY(lcViewport, "resintinker.viewport")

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
    s_viewport = this;
    m_turnTimer.setInterval(16);
    connect(&m_turnTimer, &QTimer::timeout, this, [this] {
        const double t = std::min(1.0, static_cast<double>(m_turnClock.elapsed()) / 300.0);
        const double s = t * t * (3.0 - 2.0 * t); // smoothstep
        m_camera.turnTo(core::slerp(m_turnFrom, m_turnTo, static_cast<float>(s)));
        if (t >= 1.0) {
            m_turnTimer.stop();
        }
        update();
    });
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

    setAcceptHoverEvents(true);
    if (TransformController* t = TransformController::instance()) {
        connect(t, &TransformController::placementChanged, this, &ViewportItem::updateGizmoState);
        connect(t, &TransformController::gizmoModeChanged, this, &ViewportItem::updateGizmoState);
    }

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
        m_viewSettings = prefs->view();
        connect(prefs, &Preferences::viewChanged, this, [this, prefs] {
            m_viewSettings = prefs->view();
            update(); // next frame; no item rebuild, no upload
        });
    }

    if (PrinterController* printers = PrinterController::instance()) {
        auto applyPrinter = [this, printers] {
            const auto v = printers->current().buildVolume();
            if (v.width != m_plateVolume.width || v.depth != m_plateVolume.depth ||
                v.height != m_plateVolume.height) {
                m_plateVolume = v;
                ++m_plateGeneration;
                update();
            }
        };
        applyPrinter();
        connect(printers, &PrinterController::printerChanged, this, applyPrinter);
    }
    if (SceneController* scene = SceneController::instance()) {
        connect(scene, &SceneController::objectsChanged, this, &ViewportItem::onSceneChanged);
        connect(scene, &SceneController::objectsChanged, this, [this] {
            ++m_sectionSceneGen; // the section is recomputed at the next hover
            hideSection();
        });
        connect(scene, &SceneController::selectionChanged, this, &ViewportItem::onSceneChanged);
        if (SupportController* supports = SupportController::instance()) {
            connect(supports, &SupportController::geometryChanged, this, &ViewportItem::onSceneChanged);
            connect(supports, &SupportController::activeChanged, this, [this] { update(); });
        }
        if (IslandController* islands = IslandController::instance()) {
            connect(islands, &IslandController::islandsChanged, this, [this] { update(); });
            connect(islands, &IslandController::stateChanged, this, [this] { update(); });
            connect(islands, &IslandController::focusRequested, this, [this](QVector3D p) {
                // Close-range view of the island, keeping the view direction; the orbit center goes there.
                m_camera.setTarget({p.x(), p.y(), p.z()});
                m_camera.setDistance(30.0f);
                touchPivotMarker();
                update();
            });
        }
        if (SliceController* slicing = SliceController::instance()) {
            connect(slicing, &SliceController::focusRequested, this, [this](QVector3D p) {
                // A check's problem (island, cavity, support): close-range view, orbit center there.
                m_camera.setTarget({p.x(), p.y(), p.z()});
                m_camera.setDistance(40.0f);
                touchPivotMarker();
                update();
            });
        }
        if (HollowController* hollow = HollowController::instance()) {
            connect(hollow, &HollowController::geometryChanged, this, &ViewportItem::onSceneChanged);
            connect(hollow, &HollowController::trappedChanged, this, [this] { update(); });
            connect(hollow, &HollowController::focusRequested, this, [this](QVector3D p) {
                m_camera.setTarget({p.x(), p.y(), p.z()});
                m_camera.setDistance(60.0f);
                touchPivotMarker();
                update();
            });
        }
        connect(scene, &SceneController::loadingCountChanged, this, &ViewportItem::loadingChanged);
        connect(scene, &SceneController::firstModelAdded, this, [this] {
            resetClip(); // a newly opened file starts without a clip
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

ViewportItem::~ViewportItem()
{
    if (s_viewport == this) {
        s_viewport = nullptr;
    }
}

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
    if (SupportController* supports = SupportController::instance()) {
        for (auto& shown : supports->displayItems()) {
            RenderItem item;
            item.id = shown.owner; // clicking a support in the Transform mode selects its model
            item.mesh = std::move(shown.mesh);
            switch (shown.style) {
            case SupportController::DisplayItem::Selected:
                item.style = RenderItem::SupportSelected;
                break;
            case SupportController::DisplayItem::Active:
                item.style = RenderItem::SupportActive;
                break;
            case SupportController::DisplayItem::Steep:
                item.style = RenderItem::SupportSteep;
                break;
            case SupportController::DisplayItem::Invalid:
                item.style = RenderItem::SupportInvalid;
                break;
            case SupportController::DisplayItem::Ghost:
                item.style = RenderItem::SupportGhost;
                break;
            case SupportController::DisplayItem::Normal:
                item.style = RenderItem::Support;
                break;
            }
            item.overlay = item.style == RenderItem::SupportGhost;
            item.category = shown.part == SupportController::DisplayItem::Raft    ? core::ViewCategory::Raft
                            : shown.part == SupportController::DisplayItem::Stems ? core::ViewCategory::Stems
                                                                                  : core::ViewCategory::Tips;
            const auto& b = item.mesh->bounds();
            if (b.valid && item.style != RenderItem::SupportGhost) {
                m_worldBounds.extend(b.min);
                m_worldBounds.extend(b.max);
            }
            m_items.push_back(std::move(item));
        }
    }
    if (HollowController* hollow = HollowController::instance()) {
        for (auto& shown : hollow->displayItems()) {
            RenderItem item;
            item.id = shown.owner;
            item.mesh = std::move(shown.mesh);
            item.style = shown.style == HollowController::DisplayItem::Active ? RenderItem::SupportActive
                         : shown.style == HollowController::DisplayItem::Selected
                             ? RenderItem::SupportSelected
                         : shown.style == HollowController::DisplayItem::Preview ? RenderItem::SupportGhost
                                                                                 : RenderItem::Support;
            item.overlay = item.style == RenderItem::SupportGhost;
            item.category = core::ViewCategory::Holes;
            m_items.push_back(std::move(item));
        }
    }
    ++m_itemsGeneration;
    if (hadModel != hasModel() || triangles != triangleCount()) {
        emit modelChanged();
    }
    const double top = m_worldBounds.valid ? double(m_worldBounds.max.z) : 0.0;
    if (top != m_sceneTop) {
        m_sceneTop = top;
        applyClip();
    }
    update();
}

// --- layer range clip ---------------------------------------------------------------------------------------

void ViewportItem::setLayerHeight(double mm)
{
    if (!std::isfinite(mm) || mm <= 0 || mm == m_layerHeight) {
        return;
    }
    m_layerHeight = mm; // the handles keep their heights (in mm)
    applyClip();
    m_sectionShownLayer = -1;
    m_sectionWantedLayer = -1;
}

int ViewportItem::layerCount() const
{
    return std::max(1, static_cast<int>(std::ceil(m_sceneTop / m_layerHeight - 1e-9)));
}

int ViewportItem::clipLowLayer() const
{
    if (m_clipLowMm <= -kNoClip) {
        return 0;
    }
    return std::clamp(static_cast<int>(std::lround(m_clipLowMm / m_layerHeight)), 0, layerCount() - 1);
}

int ViewportItem::clipHighLayer() const
{
    if (m_clipHighMm >= kNoClip) {
        return layerCount();
    }
    return std::clamp(static_cast<int>(std::lround(m_clipHighMm / m_layerHeight)), clipLowLayer() + 1,
                      layerCount());
}

void ViewportItem::setClipLayers(int low, int high)
{
    const int n = layerCount();
    low = std::clamp(low, 0, n - 1);
    high = std::clamp(high, low + 1, n);
    m_clipLowMm = low <= 0 ? -kNoClip : low * m_layerHeight;
    m_clipHighMm = high >= n ? kNoClip : high * m_layerHeight;
    applyClip();
}

void ViewportItem::resetClip()
{
    m_clipLowMm = -kNoClip;
    m_clipHighMm = kNoClip;
    applyClip();
}

void ViewportItem::applyClip()
{
    std::optional<core::ZRange> next;
    const bool lowSet = m_clipLowMm > -kNoClip, highSet = m_clipHighMm < kNoClip && clipHighLayer() < layerCount();
    if (lowSet || highSet) {
        next = core::ZRange{lowSet ? clipLowLayer() * m_layerHeight : -kNoClip,
                            highSet ? clipHighLayer() * m_layerHeight : kNoClip};
    }
    m_clip = next;
    emit clipChanged();
    update();
}

std::optional<core::ZRange> ViewportItem::viewClip()
{
    return s_viewport ? s_viewport->m_clip : std::nullopt;
}

// --- section under the cursor -------------------------------------------------------------------------------

void ViewportItem::hideSection()
{
    m_sectionWantedLayer = -1;
    const bool had = !m_sectionLines.empty();
    m_sectionLines.clear();
    m_sectionShownLayer = -1;
    if (m_sectionVisible) {
        m_sectionVisible = false;
        emit sectionChanged();
    }
    if (had) {
        update();
    }
}

void ViewportItem::updateSection(QPointF pos)
{
    SupportController* supports = SupportController::instance();
    if (!m_viewSettings.cursorSection || !hasModel() || m_dragButton != Qt::NoButton || m_smActive ||
        gizmoDragging() || m_turnTimer.isActive() || !supports || m_viewSettings.hidden(core::ViewCategory::Models)) {
        hideSection();
        return;
    }
    const auto placed = supports->placed(false);
    if (!placed) {
        hideSection();
        return;
    }
    const core::Ray r = rayAt(pos);
    const auto hit = core::castRay(*placed, {r.origin.x, r.origin.y, r.origin.z},
                                   {r.direction.x, r.direction.y, r.direction.z}, m_clip);
    if (!hit || hit->world.z < 0) {
        hideSection();
        return;
    }
    double z = hit->world.z;
    // Inside the material through the cut (the cap shows there): the cursor is on the cut plane.
    const core::Vec3d dir{r.direction.x, r.direction.y, r.direction.z};
    if (m_clip && core::dot(hit->worldNormal, dir) > 0) {
        if (dir.z < 0 && m_clip->high < 1e29) {
            z = m_clip->high - 0.5 * m_layerHeight;
        } else if (dir.z > 0 && m_clip->low > -1e29) {
            z = m_clip->low + 0.5 * m_layerHeight;
        }
    }
    const int layer = std::max(0, static_cast<int>(std::floor(z / m_layerHeight)));
    m_sectionPos = pos;
    m_sectionWantedLayer = layer;
    if (layer == m_sectionShownLayer && m_sectionShownGen == m_sectionSceneGen) {
        if (!m_sectionVisible) {
            m_sectionVisible = true;
            update();
        }
        emit sectionChanged();
        return;
    }
    if (!m_sectionJobRunning) {
        startSectionJob(layer);
    }
}

void ViewportItem::startSectionJob(int layer)
{
    SceneController* scene = SceneController::instance();
    if (!scene) {
        return;
    }
    struct Part
    {
        std::shared_ptr<const core::Mesh> mesh;
        core::Mat3d linear;
        core::Vec3d translation;
    };
    std::vector<Part> parts;
    for (const core::SceneObject& o : scene->scene().objects()) {
        const core::WorldTransform w = scene->worldTransform(o);
        parts.push_back({o.mesh, w.linear, w.translation});
    }
    const double z = (layer + 0.5) * m_layerHeight;
    const quint64 gen = m_sectionSceneGen;
    m_sectionJobRunning = true;
    QPointer<ViewportItem> self(this);
    (void)QtConcurrent::run([self, parts = std::move(parts), z, layer, gen] {
        std::vector<core::ContourSegment> segments;
        for (const Part& p : parts) {
            if (p.mesh) {
                core::sliceContours(*p.mesh, p.linear, p.translation, z, segments);
            }
        }
        const double area = core::contourArea(segments);
        std::vector<core::GizmoVertex> lines;
        lines.reserve(segments.size() * 2);
        for (const auto& s : segments) {
            lines.push_back({float(s.a.x), float(s.a.y), float(s.a.z), 1.0f, 0.85f, 0.2f});
            lines.push_back({float(s.b.x), float(s.b.y), float(s.b.z), 1.0f, 0.85f, 0.2f});
        }
        QMetaObject::invokeMethod(
            self.data(),
            [self, lines = std::move(lines), area, layer, gen]() mutable {
                if (!self) {
                    return;
                }
                ViewportItem* v = self.data();
                v->m_sectionJobRunning = false;
                if (gen == v->m_sectionSceneGen && v->m_sectionWantedLayer == layer) {
                    v->m_sectionLines = std::move(lines);
                    v->m_sectionShownLayer = layer;
                    v->m_sectionShownGen = gen;
                    v->m_sectionArea = area;
                    v->m_sectionText = tr("%1 · layer %2 · %3")
                                           .arg(Preferences::areaText(area, 1))
                                           .arg(layer + 1)
                                           .arg(Preferences::lengthText((layer + 1) * v->m_layerHeight, 2));
                    v->m_sectionVisible = true;
                    emit v->sectionChanged();
                    v->update();
                } else if (v->m_sectionWantedLayer >= 0) {
                    v->startSectionJob(v->m_sectionWantedLayer); // the cursor moved on meanwhile
                }
            },
            Qt::QueuedConnection);
    });
}

// --- view cube ----------------------------------------------------------------------------------------------

QVariantList ViewportItem::viewBasis() const
{
    const core::Vec3 r = m_camera.right(), u = m_camera.up(), b = m_camera.forward() * -1.0f;
    return {r.x, r.y, r.z, u.x, u.y, u.z, b.x, b.y, b.z};
}

void ViewportItem::turnView(double x, double y, double z)
{
    const core::Vec3 dir{float(x), float(y), float(z)};
    if (core::length(dir) < 1e-6f) {
        return;
    }
    hideSection();
    m_turnFrom = m_camera.orientation();
    m_turnTo = core::OrbitCamera::orientationFor(dir);
    m_turnClock.restart();
    m_turnTimer.start();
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

float ViewportItem::aspect() const
{
    return height() > 0 ? static_cast<float>(width() / height()) : 1.0f;
}

core::Aabb ViewportItem::sceneBounds() const
{
    core::Aabb box;
    const float hw = float(m_plateVolume.width / 2), hd = float(m_plateVolume.depth / 2);
    box.extend({-hw, -hd, -1.0f});
    box.extend({hw, hd, float(m_plateVolume.height)});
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
    plate.extend({float(-m_plateVolume.width / 2), float(-m_plateVolume.depth / 2), 0.0f});
    plate.extend({float(m_plateVolume.width / 2), float(m_plateVolume.depth / 2), 0.0f});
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

QVariantMap ViewportItem::cameraState() const
{
    const core::OrbitCamera::State s = m_camera.state();
    QVariantMap m{{QStringLiteral("target"), QVariantList{s.target.x, s.target.y, s.target.z}},
                  {QStringLiteral("distance"), s.distance},
                  {QStringLiteral("orientation"),
                   QVariantList{s.orientation.w, s.orientation.x, s.orientation.y, s.orientation.z}}};
    if (s.pivot) {
        m.insert(QStringLiteral("pivot"), QVariantList{s.pivot->x, s.pivot->y, s.pivot->z});
    }
    return m;
}

void ViewportItem::setCameraState(const QVariantMap& state)
{
    auto vec = [](const QVariant& v, int n, float* out) {
        const QVariantList l = v.toList();
        if (l.size() != n) {
            return false;
        }
        for (int i = 0; i < n; ++i) {
            bool ok = false;
            out[i] = l[i].toFloat(&ok);
            if (!ok || !std::isfinite(out[i])) {
                return false;
            }
        }
        return true;
    };
    float t[3];
    float q[4];
    const float distance = state.value(QStringLiteral("distance")).toFloat();
    if (!vec(state.value(QStringLiteral("target")), 3, t) ||
        !vec(state.value(QStringLiteral("orientation")), 4, q) || !(distance > 0) ||
        !std::isfinite(distance)) {
        fitView();
        return;
    }
    core::OrbitCamera::State s;
    s.target = {t[0], t[1], t[2]};
    s.distance = distance;
    s.orientation = {q[0], q[1], q[2], q[3]};
    float p[3];
    if (vec(state.value(QStringLiteral("pivot")), 3, p)) {
        s.pivot = core::Vec3{p[0], p[1], p[2]};
    }
    m_camera.setState(s);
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
    hideSection();
    m_turnTimer.stop();
    if (HollowController* hollow = HollowController::instance(); hollow && hollow->active()) {
        if (hollow->dragging()) {
            if (event->button() == Qt::RightButton) {
                hollow->endDrag(true);
                m_dragButton = Qt::NoButton;
            }
            event->accept();
            return;
        }
        if (hollow->growing() && event->button() == Qt::RightButton) {
            hollow->stopGrow();
            event->accept();
            return;
        }
        if (event->button() == Qt::LeftButton && m_dragButton == Qt::NoButton) {
            const core::Ray r = rayAt(event->position());
            // Rotation handles first (screen space, like the Free edit handles), then the holes themselves.
            int handle = -1;
            {
                const core::GizmoView gv = gizmoView();
                const auto hs = hollow->handles();
                float best = 13.0f;
                for (std::size_t k = 0; k < hs.size(); ++k) {
                    const auto px =
                        gv.project({float(hs[k].world.x), float(hs[k].world.y), float(hs[k].world.z)});
                    if (px) {
                        const float dist = std::hypot(px->x - float(event->position().x()),
                                                      px->y - float(event->position().y()));
                        if (dist < best) {
                            best = dist;
                            handle = static_cast<int>(k);
                        }
                    }
                }
            }
            if ((handle >= 0 && hollow->beginRotate(handle, {r.direction.x, r.direction.y, r.direction.z})) ||
                hollow->beginDrag({r.origin.x, r.origin.y, r.origin.z},
                                  {r.direction.x, r.direction.y, r.direction.z})) {
                m_dragButton = Qt::LeftButton;
                m_pressPos = m_lastMousePos = event->position();
                m_movedSincePress = false;
                event->accept();
                return;
            }
        }
    }
    if (SupportController* supports = SupportController::instance(); supports && supports->active()) {
        if (supports->tipDragging() || supports->moving()) {
            if (event->button() == Qt::RightButton) {
                supports->tipDragging() ? supports->endTipDrag(true) : supports->cancelMove();
                m_dragButton = Qt::NoButton;
                event->accept();
                return;
            }
        } else if (supports->growing() && event->button() == Qt::RightButton) {
            supports->stopGrow(); // right button leaves E
            event->accept();
            return;
        } else if (event->button() == Qt::LeftButton && m_dragButton == Qt::NoButton) {
            const core::Ray r = rayAt(event->position());
            // Free edit: the nearest handle within a few pixels (screen space, like the gizmo).
            int handle = -1;
            if (supports->toolKind() == SupportController::Tool::Free) {
                const core::GizmoView gv = gizmoView();
                const auto hs = supports->handles();
                float best = 13.0f;
                for (std::size_t k = 0; k < hs.size(); ++k) {
                    const auto px =
                        gv.project({float(hs[k].world.x), float(hs[k].world.y), float(hs[k].world.z)});
                    if (px) {
                        const float dist = std::hypot(px->x - float(event->position().x()),
                                                      px->y - float(event->position().y()));
                        if (dist < best) {
                            best = dist;
                            handle = static_cast<int>(k);
                        }
                    }
                }
            }
            if (supports->beginTipDrag({r.origin.x, r.origin.y, r.origin.z},
                                       {r.direction.x, r.direction.y, r.direction.z}, handle)) {
                m_dragButton = Qt::LeftButton;
                m_pressPos = m_lastMousePos = event->position();
                m_movedSincePress = false;
                event->accept();
                return;
            }
        }
    }
    if (gizmoDragging()) {
        if (event->button() == Qt::RightButton) {
            finishGizmoDrag(true); // right button cancels
        }
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && m_dragButton == Qt::NoButton &&
        m_gizmoShownMode != core::GizmoMode::None) {
        const QPointF p = event->position();
        const core::GizmoHandle h = core::hitTest(m_gizmoShownMode, gizmoView(), m_gizmoCenter,
                                                  {float(p.x()), float(p.y())}, m_gizmoZLocked);
        if (h != core::GizmoHandle::None) {
            startGizmoDrag(h, p);
            event->accept();
            return;
        }
        if (m_gizmoShownMode == core::GizmoMode::Move && m_idPickSupported && !m_pickInFlight) {
            // Might be a press on the selected model's body: ask the pick pass before navigating.
            m_bodyPickPending = true;
            m_bodyClickPending = false;
            m_bodyLatestPos = p;
            requestPick(p, PickPurpose::Body, event->modifiers());
        }
    }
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
    if (HollowController* hollow = HollowController::instance(); hollow && hollow->dragging()) {
        const core::Ray r = rayAt(event->position());
        hollow->drag({r.origin.x, r.origin.y, r.origin.z}, {r.direction.x, r.direction.y, r.direction.z});
        event->accept();
        return;
    }
    if (SupportController* supports = SupportController::instance(); supports && supports->tipDragging()) {
        const core::Ray r = rayAt(event->position());
        supports->dragTip({r.origin.x, r.origin.y, r.origin.z},
                          {r.direction.x, r.direction.y, r.direction.z});
        event->accept();
        return;
    }
    if (gizmoDragging()) {
        updateGizmoDrag(event->position(), event->modifiers());
        event->accept();
        return;
    }
    if (m_bodyPickPending) {
        m_bodyLatestPos = event->position(); // wait for the pick: body drag or navigation
        event->accept();
        return;
    }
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
    if (HollowController* hollow = HollowController::instance();
        hollow && hollow->dragging() && event->button() == Qt::LeftButton) {
        // A press and release without movement on a selected hole is a click (selects only that hole).
        const bool click = QLineF(m_pressPos, event->position()).length() < 4.0;
        hollow->endDrag(false);
        m_dragButton = Qt::NoButton;
        if (click) {
            const core::Ray r = rayAt(event->position());
            hollow->click({r.origin.x, r.origin.y, r.origin.z}, {r.direction.x, r.direction.y, r.direction.z},
                          event->modifiers().testFlag(Qt::ControlModifier));
        }
        event->accept();
        return;
    }
    if (SupportController* supports = SupportController::instance();
        supports && supports->tipDragging() && event->button() == Qt::LeftButton) {
        supports->endTipDrag(false);
        m_dragButton = Qt::NoButton;
        event->accept();
        return;
    }
    if (gizmoDragging()) {
        if (event->button() == Qt::LeftButton) {
            finishGizmoDrag(false);
        }
        m_dragButton = Qt::NoButton;
        event->accept();
        return;
    }
    if (m_bodyPickPending && event->button() == Qt::LeftButton) {
        // Released before the pick answered: the pick result selects like a click.
        m_bodyClickPending = QLineF(m_pressPos, event->position()).length() < 4.0;
        m_dragButton = Qt::NoButton;
        event->accept();
        return;
    }
    if (event->button() == m_dragButton) {
        SupportController* supports = SupportController::instance();
        HollowController* hollow = HollowController::instance();
        if (m_dragButton == Qt::LeftButton && !m_movedSincePress && hollow && hollow->active()) {
            const core::Ray r = rayAt(event->position());
            hollow->click({r.origin.x, r.origin.y, r.origin.z}, {r.direction.x, r.direction.y, r.direction.z},
                          event->modifiers().testFlag(Qt::ControlModifier));
        } else if (m_dragButton == Qt::LeftButton && !m_movedSincePress && supports && supports->active()) {
            const core::Ray r = rayAt(event->position());
            supports->click({r.origin.x, r.origin.y, r.origin.z},
                            {r.direction.x, r.direction.y, r.direction.z},
                            event->modifiers().testFlag(Qt::ControlModifier));
        } else if (m_dragButton == Qt::LeftButton && !m_movedSincePress) {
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

// ---------------------------------------------------------------------------------------------
// Gizmo

core::GizmoView ViewportItem::gizmoView() const
{
    return {m_camera, static_cast<float>(width()), static_cast<float>(height())};
}

void ViewportItem::setGizmoEnabled(bool on)
{
    if (on != m_gizmoEnabled) {
        m_gizmoEnabled = on;
        updateGizmoState();
        emit gizmoChanged();
    }
}

void ViewportItem::updateGizmoState()
{
    TransformController* t = TransformController::instance();
    auto mode = core::GizmoMode::None;
    core::Vec3 center = m_gizmoCenter;
    bool zLocked = false;
    if (t && m_gizmoEnabled && t->hasModel() && t->gizmoMode() != 0 && t->worldBounds().valid) {
        mode = static_cast<core::GizmoMode>(t->gizmoMode());
        const auto c = t->gizmoAnchor();
        center = {static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)};
        zLocked = mode == core::GizmoMode::Move && t->keepOnPlate();
    }
    if (mode == core::GizmoMode::None && gizmoDragging()) {
        finishGizmoDrag(true);
    }
    if (mode != m_gizmoShownMode || core::length(center - m_gizmoCenter) > 0.0f ||
        zLocked != m_gizmoZLocked) {
        if (mode != m_gizmoShownMode) {
            m_gizmoHighlight = core::GizmoHandle::None;
        }
        m_gizmoShownMode = mode;
        m_gizmoCenter = center;
        m_gizmoZLocked = zLocked;
        update();
    }
}

void ViewportItem::hoverLeaveEvent(QHoverEvent* event)
{
    hideSection();
    if (SupportController* supports = SupportController::instance()) {
        supports->leave();
    }
    if (HollowController* hollow = HollowController::instance()) {
        hollow->leave();
    }
    QQuickRhiItem::hoverLeaveEvent(event);
}

core::Ray ViewportItem::rayAt(QPointF itemPos) const
{
    const float ndcX = static_cast<float>(2.0 * itemPos.x() / std::max(width(), 1.0) - 1.0);
    const float ndcY = static_cast<float>(1.0 - 2.0 * itemPos.y() / std::max(height(), 1.0));
    return m_camera.rayThroughNdc(ndcX, ndcY, aspect());
}

void ViewportItem::hoverMoveEvent(QHoverEvent* event)
{
    if (SupportController* supports = SupportController::instance(); supports && supports->active()) {
        const core::Ray r = rayAt(event->position());
        supports->hover({r.origin.x, r.origin.y, r.origin.z}, {r.direction.x, r.direction.y, r.direction.z});
    }
    if (HollowController* hollow = HollowController::instance(); hollow && hollow->active()) {
        const core::Ray r = rayAt(event->position());
        hollow->hover({r.origin.x, r.origin.y, r.origin.z}, {r.direction.x, r.direction.y, r.direction.z});
    }
    updateSection(event->position());
    if (m_gizmoShownMode != core::GizmoMode::None && !gizmoDragging()) {
        const QPointF p = event->position();
        QElapsedTimer timer;
        timer.start();
        const core::GizmoHandle h = core::hitTest(m_gizmoShownMode, gizmoView(), m_gizmoCenter,
                                                  {float(p.x()), float(p.y())}, m_gizmoZLocked);
        m_gizmoMaxHitMs = std::max(m_gizmoMaxHitMs, static_cast<double>(timer.nsecsElapsed()) / 1e6);
        if (h != m_gizmoHighlight) {
            m_gizmoHighlight = h;
            update();
        }
    }
    QQuickRhiItem::hoverMoveEvent(event);
}

bool ViewportItem::eventFilter(QObject* watched, QEvent* event)
{
    if (gizmoDragging() && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) &&
        static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        if (event->type() == QEvent::KeyPress) {
            finishGizmoDrag(true);
        }
        event->accept();
        return true; // neither the "gizmo off" shortcut nor the focused item (e.g. the model list) see it
    }
    return QQuickRhiItem::eventFilter(watched, event);
}

void ViewportItem::startGizmoDrag(core::GizmoHandle handle, QPointF pos, core::Vec3 grab)
{
    TransformController* t = TransformController::instance();
    if (!t || !t->beginDrag()) {
        return;
    }
    m_gizmoDrag = {};
    m_gizmoDrag.handle = handle;
    m_gizmoDrag.start = {float(pos.x()), float(pos.y())};
    m_gizmoDrag.center = m_gizmoCenter;
    m_gizmoDrag.grab = grab;
    m_gizmoDrag.viewAxis = core::normalize(m_camera.eye() - m_gizmoCenter);
    m_gizmoDrag.lastPos = pos;
    m_gizmoHighlight = handle == core::GizmoHandle::Body ? core::GizmoHandle::None : handle;
    if (window()) {
        window()->installEventFilter(this);
    }
    update();
}

void ViewportItem::updateGizmoDrag(QPointF pos, Qt::KeyboardModifiers modifiers)
{
    TransformController* t = TransformController::instance();
    if (!t || !gizmoDragging()) {
        return;
    }
    QElapsedTimer timer;
    timer.start();
    struct Measure
    {
        QElapsedTimer& t;
        double& max;
        ~Measure() { max = std::max(max, static_cast<double>(t.nsecsElapsed()) / 1e6); }
    } measure{timer, m_gizmoMaxUpdateMs};
    m_gizmoDrag.lastPos = pos;
    m_gizmoDrag.lastModifiers = modifiers;
    const bool snap = modifiers & Qt::ControlModifier;
    const core::GizmoView view = gizmoView();
    const core::Vec2f now{float(pos.x()), float(pos.y())};
    const core::GizmoHandle h = m_gizmoDrag.handle;
    const int axis = core::handleAxis(h);
    static constexpr core::Vec3 kAxes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    auto toD = [](core::Vec3 v) { return core::Vec3d{v.x, v.y, v.z}; };
    auto fmt = [](double v, int prec = 1) { return QString::number(v, 'f', prec); };
    auto signedMm = [&](double v) {
        return (v >= 0 ? QStringLiteral("+") : QString()) + fmt(v) + QStringLiteral(" mm");
    };
    QString label;

    switch (h) {
    case core::GizmoHandle::AxisX:
    case core::GizmoHandle::AxisY:
    case core::GizmoHandle::AxisZ:
        if (m_gizmoShownMode == core::GizmoMode::Scale) {
            double r = core::axisScaleRatio(view, m_gizmoDrag.center, kAxes[axis], m_gizmoDrag.start, now);
            if (snap) {
                r = std::max(0.05, std::round(r * 20.0) / 20.0);
            }
            t->dragScale(axis, r);
            label = fmt(r * 100.0, 0) + QStringLiteral(" %");
        } else if (const auto along = core::axisDragDistance(view, m_gizmoDrag.center, kAxes[axis],
                                                             m_gizmoDrag.start, now)) {
            const double dist = snap ? core::snapTo(*along, 1.0f) : *along;
            t->dragMove(toD(kAxes[axis] * static_cast<float>(dist)));
            label = signedMm(dist);
        }
        break;
    case core::GizmoHandle::PlaneXY:
    case core::GizmoHandle::PlaneXZ:
    case core::GizmoHandle::PlaneYZ:
    case core::GizmoHandle::Body: {
        const core::Vec3 origin = h == core::GizmoHandle::Body ? m_gizmoDrag.grab : m_gizmoDrag.center;
        const core::Vec3 normal = h == core::GizmoHandle::Body ? kAxes[2] : kAxes[axis];
        if (auto delta = core::planeDragDelta(view, origin, normal, m_gizmoDrag.start, now)) {
            if (snap) {
                *delta = {core::snapTo(delta->x, 1.0f), core::snapTo(delta->y, 1.0f),
                          core::snapTo(delta->z, 1.0f)};
            }
            t->dragMove(toD(*delta));
            QStringList parts;
            const char* names = "XYZ";
            const float comps[3] = {delta->x, delta->y, delta->z};
            for (int i = 0; i < 3; ++i) {
                if (i != (h == core::GizmoHandle::Body ? 2 : axis)) {
                    parts << QStringLiteral("%1 %2").arg(QLatin1Char(names[i])).arg(signedMm(comps[i]));
                }
            }
            label = parts.join(QStringLiteral("  "));
        }
        break;
    }
    case core::GizmoHandle::RingX:
    case core::GizmoHandle::RingY:
    case core::GizmoHandle::RingZ:
    case core::GizmoHandle::RingView: {
        const core::Vec3 a = h == core::GizmoHandle::RingView ? m_gizmoDrag.viewAxis : kAxes[axis];
        const float raw = core::ringDragAngle(view, m_gizmoDrag.center, a, m_gizmoDrag.start, now);
        double deg = core::radToDegD(m_gizmoDrag.angle.update(raw));
        if (snap) {
            deg = core::snapTo(static_cast<float>(deg), static_cast<float>(t->rotationStep()));
        }
        t->dragRotate(toD(a), deg);
        label = fmt(deg) + QStringLiteral("°");
        break;
    }
    case core::GizmoHandle::Uniform: {
        double r = core::uniformScaleRatio(view, m_gizmoDrag.center, m_gizmoDrag.start, now);
        if (snap) {
            r = std::max(0.05, std::round(r * 20.0) / 20.0);
        }
        t->dragScale(-1, r);
        label = fmt(r * 100.0, 0) + QStringLiteral(" %");
        break;
    }
    default:
        break;
    }
    if (!label.isEmpty()) {
        setGizmoLabel(label, pos + QPointF(18, 18));
    }
}

void ViewportItem::finishGizmoDrag(bool cancel)
{
    if (!gizmoDragging()) {
        return;
    }
    m_gizmoDrag.handle = core::GizmoHandle::None;
    if (window()) {
        window()->removeEventFilter(this);
    }
    if (TransformController* t = TransformController::instance()) {
        cancel ? t->cancelDrag() : t->endDrag();
    }
    setGizmoLabel({}, {});
    update();
}

void ViewportItem::setGizmoLabel(const QString& text, QPointF pos)
{
    if (text != m_gizmoLabel || pos != m_gizmoLabelPos) {
        m_gizmoLabel = text;
        m_gizmoLabelPos = pos;
        emit gizmoLabelChanged();
    }
}

void ViewportItem::wheelEvent(QWheelEvent* event)
{
    hideSection();
    m_turnTimer.stop();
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
    if (m_pickPurpose == PickPurpose::Body) {
        m_pickInFlight = false;
        m_bodyPickPending = false;
        TransformController* t = TransformController::instance();
        const bool onSelected = t && objectId != 0 && distance > 0.0f && SceneController::instance() &&
                                SceneController::instance()->singleSelection() == objectId;
        if (m_bodyClickPending) {
            m_bodyClickPending = false;
            if (SceneController* scene = SceneController::instance()) {
                scene->selectObject(objectId, m_pickModifiers);
            }
            emit selectPickApplied(objectId);
        } else if (onSelected && m_dragButton == Qt::LeftButton) {
            const core::Ray ray = m_pickCamera.rayThroughNdc(static_cast<float>(m_pickNdc.x()),
                                                             static_cast<float>(m_pickNdc.y()), aspect());
            startGizmoDrag(core::GizmoHandle::Body, m_pressPos, ray.origin + ray.direction * distance);
            m_dragButton = Qt::NoButton;
            if (m_bodyLatestPos != m_pressPos) {
                updateGizmoDrag(m_bodyLatestPos, m_pickModifiers);
            }
        } else if (m_dragButton == Qt::LeftButton) {
            // Not the selected model: continue as a normal press (navigation / click).
            m_lastMousePos = m_bodyLatestPos;
            m_movedSincePress = QLineF(m_pressPos, m_bodyLatestPos).length() >= 4.0;
        }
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
    hideSection();
    m_turnTimer.stop();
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
    if (gizmoDragging()) {
        updateGizmoDrag(m_gizmoDrag.lastPos,
                        m_gizmoDrag.lastModifiers); // follow the cursor in the moving view
    }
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
        if (moved) {
            emit viewBasisChanged();
        }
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
        m_gpuTimeMsPublished = m_gpuTimeMs;
        emit statsChanged();
    }
}

bool ViewportItem::overhangsShown() const
{
    const SupportController* supports = SupportController::instance();
    return m_viewSettings.overhangs && supports && supports->active();
}

bool ViewportItem::trappedMarkersShown() const
{
    const HollowController* hollow = HollowController::instance();
    return hollow && hollow->checkEnabled() && (hollow->checked() || hollow->stale());
}

bool ViewportItem::islandMarkersShown() const
{
    const IslandController* islands = IslandController::instance();
    return islands && islands->enabled() && (islands->checked() || islands->stale());
}
