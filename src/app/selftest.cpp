#include "selftest.h"

#include "homecontroller.h"

#include "preferences.h"
#include "printercontroller.h"
#include "resincontroller.h"
#include "resintinker/core/formats/anycubic.hpp"
#include "resintinker/core/formats/ctb.hpp"
#include "resintinker/core/formats/registry.hpp"
#include "resintinker/settings/settingsstore.hpp"
#include "scenecontroller.h"
#include "slicecontroller.h"
#include "transformcontroller.h"
#include "viewportitem.h"
#include "resintinker/core/printstats.hpp"

#include <qpa/qwindowsysteminterface.h>

#include <QCoreApplication>
#include <QDir>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickItem>
#include <QRegularExpression>
#include <QQuickWindow>
#include <QStringList>
#include <QTimer>
#include <QWheelEvent>
#include <array>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace {

// Scrolls the nearest Flickable ancestor so that `item` is in the middle of its view (panels scroll).
void scrollIntoView(QQuickItem* item)
{
    for (QQuickItem* p = item ? item->parentItem() : nullptr; p; p = p->parentItem()) {
        if (p->inherits("QQuickFlickable")) {
            auto* content = p->property("contentItem").value<QQuickItem*>();
            if (!content) {
                return;
            }
            const QPointF pos = item->mapToItem(content, QPointF(0, item->height() / 2));
            const double maxY = std::max(0.0, p->property("contentHeight").toDouble() - p->height());
            p->setProperty("contentY", std::clamp(pos.y() - p->height() / 2, 0.0, maxY));
            return;
        }
    }
}
// Shortcuts need the active window; activation is asynchronous under X11/Xvfb: wait for it (max 2 s).
void activateAndWait(QQuickWindow* window)
{
    window->requestActivate();
    QElapsedTimer t;
    t.start();
    while (!window->isActive() && t.elapsed() < 2000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    QCoreApplication::processEvents();
}

// CI runners (GitHub Actions sets CI) are slow and shared: speed budgets are not enforced there and waits are
// 10× longer. Performance is checked locally on real hardware before pushing.
bool onCi()
{
    return qEnvironmentVariableIsSet("CI");
}

int waitMs(int ms)
{
    return onCi() ? ms * 10 : ms;
}

struct Checker
{
    QStringList failures;
    void expect(bool ok, const QString& what)
    {
        if (!ok) {
            failures << what;
        }
    }
    // Timing budgets are enforced in optimized builds only; debug/sanitizer builds (CI GUI job) just log
    // them.
    void timing(bool ok, const QString& what)
    {
#if defined(NDEBUG) && !defined(RESINTINKER_SANITIZERS_BUILD)
        if (!onCi()) {
            expect(ok, what);
        } else if (!ok) {
            qInfo("self-test: timing not enforced on CI: %s", qPrintable(what));
        }
#else
        if (!ok) {
            qInfo("self-test: timing not enforced in this build: %s", qPrintable(what));
        }
#endif
    }
    void near(double actual, double expected, const QString& what, double eps = 1e-3)
    {
        expect(std::abs(actual - expected) <= eps,
               QStringLiteral("%1: expected %2, got %3").arg(what).arg(expected).arg(actual));
    }
};

} // namespace

void runTransformSelfTest(QQuickWindow* window, ViewportItem* viewport, TransformController* t,
                          const QString& screenshot)
{
    auto* poll = new QTimer(viewport);
    auto deadline = std::make_shared<QElapsedTimer>();
    deadline->start();
    QObject::connect(poll, &QTimer::timeout, viewport, [=] {
        if (viewport->loading() || viewport->lastLoadMs() <= 0 || !t->hasModel()) {
            if (deadline->elapsed() > waitMs(30000)) {
                poll->stop();
                qWarning("self-test-transform: FAIL (model was not shown within 30 s)");
                QCoreApplication::exit(EXIT_FAILURE);
            }
            return;
        }
        poll->stop();
        // The renderer reports uploads one frame late; let the initial upload be counted first.
        QTimer::singleShot(500, viewport, [=] {
            auto c = std::make_shared<Checker>();
            const quint64 uploads = viewport->vertexUploads();
            const qint64 frames = viewport->frameCount();
            const double size0 = t->sizeX();

            t->setPosition(0, 20);
            c->near(t->posX(), 20, QStringLiteral("posX after move"));
            c->near(t->worldBounds().center().x, 20, QStringLiteral("world center X after move"));

            t->rotateStep(0, +1);
            c->near(t->rotX(), 90, QStringLiteral("rotX after +90"));
            c->near(t->worldBounds().min.z, 0, QStringLiteral("min Z after rotation (keep on plate)"));
            c->near(t->worldBounds().center().x, 20, QStringLiteral("world center X after rotation"));

            t->setScalePercent(0, 120);
            c->near(t->scaleY(), 120, QStringLiteral("proportional scale Y"));
            c->near(t->sizeX(), 1.2 * size0, QStringLiteral("size X after 120%"), 1e-2);

            const auto before = t->worldBounds();
            t->apply();
            c->near(t->rotX(), 0, QStringLiteral("rotX after Apply"));
            c->near(t->scaleX(), 100, QStringLiteral("scaleX after Apply"));
            c->near(t->worldBounds().min.z, before.min.z,
                    QStringLiteral("model did not move on Apply (min Z)"));
            c->near(t->worldBounds().max.y, before.max.y,
                    QStringLiteral("model did not move on Apply (max Y)"));

            SceneController::instance()->undo();
            c->near(t->rotX(), 90, QStringLiteral("rotX after undo of Apply"));
            c->near(t->scaleX(), 120, QStringLiteral("scaleX after undo of Apply"));
            SceneController::instance()->redo();
            c->expect(!t->canApply(), QStringLiteral("nothing to apply after redo of Apply"));

            c->expect(!t->outOfVolume(),
                      QStringLiteral("model inside the volume before moving it out: %1, size %2 x %3 x %4")
                          .arg(t->volumeWarning())
                          .arg(t->sizeX())
                          .arg(t->sizeY())
                          .arg(t->sizeZ()));
            t->setPosition(0, 60); // partly beyond the +X edge, still in view
            c->expect(t->outOfVolume() && t->volumeWarning().contains(QStringLiteral("+X")),
                      QStringLiteral("out-of-volume warning names +X"));
            c->near(t->posX(), 60, QStringLiteral("posX near the edge"));

            // Screenshot with the red tint, then come back and zoom at the (moved, rotated) model.
            QTimer::singleShot(600, viewport, [=] {
                const bool saved = window->grabWindow().save(screenshot);
                c->expect(saved, QStringLiteral("screenshot saved"));
                SceneController::instance()->undo();
                c->expect(!t->outOfVolume(), QStringLiteral("back inside after undo"));
                viewport->fitView();

                auto sources = std::make_shared<QStringList>();
                QObject::connect(viewport, &ViewportItem::pickApplied, viewport,
                                 [sources](const QString& s) { sources->append(s); });
                QTimer::singleShot(400, viewport, [=] {
                    const QPointF scenePos =
                        viewport->mapToScene({viewport->width() / 2, viewport->height() / 2});
                    QWheelEvent ev(scenePos, window->mapToGlobal(scenePos), QPoint(), QPoint(0, 120),
                                   Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                    QCoreApplication::sendEvent(window, &ev);
                });
                QTimer::singleShot(1500, viewport, [=] {
                    c->expect(!sources->isEmpty() && sources->constFirst() == QLatin1String("model"),
                              QStringLiteral("zoom pick hits the transformed model (got: %1)")
                                  .arg(sources->join(QStringLiteral(", "))));
                    c->expect(viewport->frameCount() > frames, QStringLiteral("frames were rendered"));
                    c->expect(viewport->vertexUploads() == uploads,
                              QStringLiteral("no vertex re-upload (before %1, after %2)")
                                  .arg(uploads)
                                  .arg(viewport->vertexUploads()));
                    const bool ok = c->failures.isEmpty();
                    qInfo("self-test-transform: %s, screenshot %s", ok ? "PASS" : "FAIL",
                          qPrintable(screenshot));
                    for (const QString& f : c->failures) {
                        qWarning("self-test-transform:   %s", qPrintable(f));
                    }
                    QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
                });
            });
        });
    });
    poll->start(250);
}

namespace {

bool footprintsOverlap(SceneController* scene)
{
    const auto& objs = scene->scene().objects();
    for (std::size_t i = 0; i < objs.size(); ++i) {
        for (std::size_t j = i + 1; j < objs.size(); ++j) {
            const auto a = scene->worldTransform(objs[i]).bounds;
            const auto b = scene->worldTransform(objs[j]).bounds;
            if (a.min.x < b.max.x && b.min.x < a.max.x && a.min.y < b.max.y && b.min.y < a.max.y) {
                return true;
            }
        }
    }
    return false;
}

// QML items are found through the visual tree (Flickable content is not a QObject child of the window).
QQuickItem* findItem(QQuickItem* root, const QString& name)
{
    if (!root) {
        return nullptr;
    }
    if (root->objectName() == name) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findItem(child, name)) {
            return found;
        }
    }
    return nullptr;
}

void doubleClickAt(QQuickWindow* window, ViewportItem* viewport, QPointF itemPos,
                   Qt::MouseButton button = Qt::LeftButton)
{
    const QPointF scenePos = viewport->mapToScene(itemPos);
    const QPointF global = window->mapToGlobal(scenePos);
    auto send = [&](QEvent::Type type, Qt::MouseButtons buttons) {
        QMouseEvent e(type, scenePos, global, button, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(window, &e);
    };
    // Same order as real input in Qt 6.
    send(QEvent::MouseButtonPress, button);
    send(QEvent::MouseButtonRelease, Qt::NoButton);
    send(QEvent::MouseButtonPress, button);
    send(QEvent::MouseButtonDblClick, button);
    send(QEvent::MouseButtonRelease, Qt::NoButton);
}

void clickAt(QQuickWindow* window, ViewportItem* viewport, QPointF itemPos)
{
    const QPointF scenePos = viewport->mapToScene(itemPos);
    const QPointF global = window->mapToGlobal(scenePos);
    QMouseEvent press(QEvent::MouseButtonPress, scenePos, global, Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(window, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, scenePos, global, Qt::LeftButton, Qt::NoButton,
                        Qt::NoModifier);
    QCoreApplication::sendEvent(window, &release);
}

} // namespace

void runSceneSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                      TransformController* t, const QUrl& file, const QString& screenshot)
{
    using resintinker::core::ObjectId;
    auto c = std::make_shared<Checker>();
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-scene: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-scene:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    // Steps run one after another with a pause, so frames (and asynchronous picks) can happen.
    auto steps = std::make_shared<std::vector<std::function<void()>>>();
    auto next = std::make_shared<std::function<void()>>();
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, viewport, [next] { (*next)(); }); };
    auto ids = std::make_shared<std::vector<ObjectId>>();

    // 1. Wait for the first model, then add the same file again.
    steps->push_back([=] {
        auto* poll = new QTimer(viewport);
        auto deadline = std::make_shared<QElapsedTimer>();
        deadline->start();
        QObject::connect(poll, &QTimer::timeout, viewport, [=] {
            const bool firstReady = scene->count() == 1 && scene->loadingCount() == 0;
            if (firstReady) {
                poll->stop();
                poll->deleteLater();
                // The generated sphere is 60 mm: shrink and move the first one so a second fits beside it.
                const auto& first = scene->scene().objects().front();
                auto p = first.placement;
                p.scale = {0.5, 0.5, 0.5};
                p.position = {-45, 0};
                scene->setPlacement(first.id, p, {});
                scene->addFile(file);
                later(0);
            } else if (deadline->elapsed() > waitMs(30000)) {
                poll->stop();
                c->expect(false, QStringLiteral("first model was not loaded within 30 s"));
                finish();
            }
        });
        poll->start(100);
    });
    steps->push_back([=] {
        auto* poll = new QTimer(viewport);
        QObject::connect(poll, &QTimer::timeout, viewport, [=] {
            if (scene->count() == 2 && scene->loadingCount() == 0) {
                poll->stop();
                poll->deleteLater();
                for (const auto& o : scene->scene().objects()) {
                    ids->push_back(o.id);
                }
                c->expect(!footprintsOverlap(scene), QStringLiteral("second model placed without overlap"));
                c->expect(scene->scene().selection() == std::vector<ObjectId>{(*ids)[1]},
                          QStringLiteral("added model is selected"));
                // Frame model A alone, then click the view center: A must get selected.
                scene->selectObject((*ids)[0], Qt::NoModifier);
                viewport->fitView();
                scene->clearSelection();
                later(500);
            }
        });
        poll->start(100);
    });
    // 2. Click selection.
    steps->push_back([=] {
        clickAt(window, viewport, {viewport->width() / 2, viewport->height() / 2});
        later(800);
    });
    steps->push_back([=] {
        c->expect(scene->scene().selection() == std::vector<ObjectId>{(*ids)[0]},
                  QStringLiteral("click in the viewport selects model A (selection size %1)")
                      .arg(scene->selectionCount()));
        // Double-click slightly off the center of model A: the orbit center moves onto its surface,
        // the camera does not move.
        auto eyeBefore = std::make_shared<resintinker::core::Vec3>(viewport->camera().eye());
        auto pivotSignal = std::make_shared<int>(-1);
        QObject::connect(
            viewport, &ViewportItem::pivotPickApplied, viewport,
            [pivotSignal](bool hit) { *pivotSignal = hit ? 1 : 0; }, Qt::SingleShotConnection);
        doubleClickAt(window, viewport, {viewport->width() / 2 + 15, viewport->height() / 2 + 10});
        QTimer::singleShot(800, viewport, [=] {
            const auto& cam = viewport->camera();
            c->expect(*pivotSignal == 1,
                      QStringLiteral("double-click on the model hit it (%1)").arg(*pivotSignal));
            c->expect(cam.pivot().has_value(), QStringLiteral("double-click sets the orbit center"));
            c->expect(resintinker::core::length(cam.eye() - *eyeBefore) < 1e-2f,
                      QStringLiteral("camera does not move when the orbit center is set"));
            if (cam.pivot()) {
                // The pivot lies on model A's surface: inside its world bounds (slightly inflated).
                const auto b = scene->worldTransform(*scene->scene().find((*ids)[0])).bounds;
                const auto p = *cam.pivot();
                c->expect(p.x > b.min.x - 0.5 && p.x < b.max.x + 0.5 && p.y > b.min.y - 0.5 &&
                              p.y < b.max.y + 0.5 && p.z > b.min.z - 0.5 && p.z < b.max.z + 0.5,
                          QStringLiteral("orbit center on model A (%1, %2, %3)").arg(p.x).arg(p.y).arg(p.z));
            }
            c->expect(viewport->pivotVisible(),
                      QStringLiteral("orbit center marker shown after double-click"));
            // Right double-click: back to the selected model's center (A is selected by the clicks above).
            const auto eye = viewport->camera().eye();
            doubleClickAt(window, viewport, {40, 40}, Qt::RightButton);
            const auto centerA = scene->worldTransform(*scene->scene().find((*ids)[0])).bounds.center();
            const auto* pv = &viewport->camera().pivot();
            c->expect(pv->has_value() && resintinker::core::length(
                                             **pv - resintinker::core::Vec3{float(centerA.x), float(centerA.y),
                                                                           float(centerA.z)}) < 1e-3f,
                      QStringLiteral("right double-click: orbit center at the selected model's center"));
            c->expect(resintinker::core::length(viewport->camera().eye() - eye) < 1e-2f,
                      QStringLiteral("right double-click does not move the camera"));
            clickAt(window, viewport, {4, 4}); // background in the top-left corner
            later(800);
        });
    });
    steps->push_back([=] {
        // No selection: right double-click puts the orbit center on the plate center.
        doubleClickAt(window, viewport, {40, 40}, Qt::RightButton);
        const auto& pv = viewport->camera().pivot();
        c->expect(pv.has_value() && resintinker::core::length(*pv) < 1e-3f,
                  QStringLiteral("right double-click without selection: orbit center at the plate center"));
        later(0);
    });
    steps->push_back([=] {
        c->expect(scene->selectionCount() == 0, QStringLiteral("click on empty space clears the selection"));
        auto* arrange = findItem(window->contentItem(), QStringLiteral("arrangeButton"));
        auto* spacing = findItem(window->contentItem(), QStringLiteral("arrangeSpacing"));
        c->expect(arrange && arrange->isEnabled() && arrange->isVisible(),
                  QStringLiteral("Arrange is usable without a selection"));
        c->expect(spacing && spacing->isEnabled(),
                  QStringLiteral("spacing field is usable without a selection"));
        viewport->resetView();
        // 3. Per-model transforms.
        scene->selectObject((*ids)[0], Qt::NoModifier);
        t->rotateStep(0, +1);
        scene->selectObject((*ids)[1], Qt::NoModifier);
        c->near(t->rotX(), 0, QStringLiteral("model B keeps its own rotation"));
        c->near(scene->scene().find((*ids)[0])->placement.rotationDeg.x, 90,
                QStringLiteral("model A rotated"));
        scene->selectObject((*ids)[0], Qt::ControlModifier);
        c->expect(t->hint() == QLatin1String("Select a single model"),
                  QStringLiteral("hint with two selected"));
        scene->selectObject((*ids)[1], Qt::NoModifier);
        later(300);
    });
    // 4. Duplicate: fast, no new vertex buffer.
    auto uploads = std::make_shared<quint64>(0);
    steps->push_back([=] {
        *uploads = viewport->vertexUploads();
        QElapsedTimer timer;
        timer.start();
        scene->duplicateSelected();
        const double ms = static_cast<double>(timer.nsecsElapsed()) / 1e6;
        qInfo("self-test-scene: duplicate took %.3f ms", ms);
        c->timing(ms < 16.0, QStringLiteral("duplicate within one frame (%1 ms)").arg(ms));
        c->expect(scene->count() == 3, QStringLiteral("three models after duplicate"));
        const auto& objs = scene->scene().objects();
        c->expect(objs.size() == 3 && objs[2].mesh == objs[1].mesh, QStringLiteral("copy shares the mesh"));
        later(500);
    });
    steps->push_back([=] {
        c->expect(viewport->vertexUploads() == *uploads, QStringLiteral("no vertex upload for the copy"));
        // 5. Delete + undo, clear + undo.
        scene->removeSelected();
        c->expect(scene->count() == 2, QStringLiteral("delete removes the copy"));
        scene->undo();
        c->expect(scene->count() == 3, QStringLiteral("undo brings the copy back"));
        scene->clear();
        c->expect(scene->count() == 0, QStringLiteral("clear plate"));
        scene->undo();
        c->expect(scene->count() == 3, QStringLiteral("undo clear plate"));
        // 6. Arrange.
        scene->arrange();
        c->expect(!footprintsOverlap(scene), QStringLiteral("arrange leaves no overlaps"));
        scene->selectObject((*ids)[0], Qt::NoModifier);
        viewport->fitView();
        scene->clearSelection();
        viewport->resetView();
        later(600);
    });
    (*next)();
}

// ---------------------------------------------------------------------------------------------

void runGizmoSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                      TransformController* t, const QString& screenshot)
{
    using namespace resintinker::core;
    auto c = std::make_shared<Checker>();
    auto steps = std::make_shared<std::vector<std::function<void()>>>();
    auto next = std::make_shared<std::function<void()>>();
    auto finish = [=] {
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-gizmo: slowest drag update %.3f ms, slowest hover hit test %.3f ms, %lld triangles",
              viewport->gizmoMaxUpdateMs(), viewport->gizmoMaxHitMs(),
              static_cast<long long>(viewport->triangleCount()));
        qInfo("self-test-gizmo: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-gizmo:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, viewport, [next] { (*next)(); }); };
    auto mouse = [=](QEvent::Type type, QPointF itemPos, Qt::MouseButton button, Qt::MouseButtons buttons) {
        const QPointF scenePos = viewport->mapToScene(itemPos);
        QMouseEvent e(type, scenePos, window->mapToGlobal(scenePos), button, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(window, &e);
    };
    auto px = [=](Vec3 p) {
        const auto v = viewport->gizmoView().project(p);
        return v ? QPointF(v->x, v->y) : QPointF(-1, -1);
    };
    auto axisPoint = [=](Vec3 axis, float fraction, float extraMm = 0.0f) {
        const Vec3 center = viewport->gizmoCenter();
        return center + axis * (gizmoScale(viewport->gizmoView(), center) * fraction + extraMm);
    };
    // Drag with intermediate moves (one per waypoint, 30 ms apart), then release.
    auto drag = [=](std::vector<QPointF> path, int pauseAfterFirstMs, std::function<void()> done) {
        mouse(QEvent::MouseButtonPress, path.front(), Qt::LeftButton, Qt::LeftButton);
        auto i = std::make_shared<std::size_t>(1);
        auto tick = std::make_shared<std::function<void()>>();
        *tick = [=] {
            if (*i < path.size()) {
                mouse(QEvent::MouseMove, path[*i], Qt::NoButton, Qt::LeftButton);
                const int delay = (*i == 1 && pauseAfterFirstMs > 0) ? pauseAfterFirstMs : 30;
                ++*i;
                QTimer::singleShot(delay, viewport, *tick);
            } else {
                mouse(QEvent::MouseButtonRelease, path.back(), Qt::LeftButton, Qt::NoButton);
                QTimer::singleShot(100, viewport, done);
            }
        };
        QTimer::singleShot(30, viewport, *tick);
    };
    auto lerpPath = [](QPointF a, QPointF b, int n) {
        std::vector<QPointF> p;
        for (int k = 0; k <= n; ++k) {
            p.push_back(a + (b - a) * (double(k) / n));
        }
        return p;
    };
    auto uploads = std::make_shared<quint64>(0);
    auto start = std::make_shared<Placement>();

    // 0. Wait for the model (selected after loading), show the move gizmo.
    steps->push_back([=] {
        auto* poll = new QTimer(viewport);
        auto deadline = std::make_shared<QElapsedTimer>();
        deadline->start();
        QObject::connect(poll, &QTimer::timeout, viewport, [=] {
            if (t->hasModel() && viewport->lastLoadMs() > 0) {
                poll->stop();
                poll->deleteLater();
                *uploads = viewport->vertexUploads();
                t->setGizmoMode(1);
                later(300);
            } else if (deadline->elapsed() > waitMs(30000)) {
                poll->stop();
                c->expect(false, QStringLiteral("model not loaded within 30 s"));
                finish();
            }
        });
        poll->start(100);
    });
    // 1. Move along X by 20 mm, pausing 1.3 s in the middle of the drag: one undo step.
    steps->push_back([=] {
        c->expect(viewport->gizmoShownMode() == GizmoMode::Move, QStringLiteral("move gizmo shown"));
        *start = t->placement();
        const QPointF a = px(axisPoint({1, 0, 0}, 0.6f));
        c->expect(hitTest(GizmoMode::Move, viewport->gizmoView(), viewport->gizmoCenter(),
                          {float(a.x()), float(a.y())}, t->keepOnPlate()) == GizmoHandle::AxisX,
                  QStringLiteral("X arrow under the cursor"));
        const QPointF b = px(axisPoint({1, 0, 0}, 0.6f, 20.0f));
        drag(lerpPath(a, b, 6), 1300, [=] {
            c->near(t->posX() - start->position.x, 20.0, QStringLiteral("move along X"), 0.3);
            c->near(t->posY(), start->position.y, QStringLiteral("Y unchanged"), 1e-6);
            scene->undo();
            c->near(t->posX(), start->position.x, QStringLiteral("one undo step for the whole drag"), 1e-6);
            scene->redo();
            later(100);
        });
    });
    // 2. Cancel with Esc during the drag: back to the start, no undo step.
    steps->push_back([=] {
        const double before = t->posX();
        const QPointF a = px(axisPoint({1, 0, 0}, 0.6f));
        const QPointF b = px(axisPoint({1, 0, 0}, 0.6f, 15.0f));
        mouse(QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::LeftButton);
        mouse(QEvent::MouseMove, b, Qt::NoButton, Qt::LeftButton);
        c->expect(std::abs(t->posX() - before) > 5.0, QStringLiteral("drag moved before cancel"));
        QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(window, &esc);
        mouse(QEvent::MouseButtonRelease, b, Qt::LeftButton, Qt::NoButton);
        c->near(t->posX(), before, QStringLiteral("Esc cancels the drag"), 1e-6);
        c->expect(t->gizmoMode() == 1, QStringLiteral("Esc during a drag keeps the gizmo"));
        scene->undo();
        c->near(t->posX(), start->position.x, QStringLiteral("cancelled drag left no undo step"), 1e-6);
        scene->redo();
        later(100);
    });
    // 3. Rotate 45 degrees around Z along the ring.
    auto startAnchor = std::make_shared<Vec3d>();
    steps->push_back([=] {
        t->setGizmoMode(2);
        *start = t->placement();
        *startAnchor = t->gizmoAnchor();
        later(200);
    });
    steps->push_back([=] {
        std::vector<QPointF> path;
        // From 20 to 65 degrees: away from the points the Z ring shares with the X and Y rings, and not a
        // multiple of 90 degrees (where the bounding-box center would coincide by symmetry).
        for (int k = 0; k <= 12; ++k) {
            const float a = degToRad(20.0f) + 0.25f * kPi * float(k) / 12.0f;
            path.push_back(px(axisPoint({std::cos(a), std::sin(a), 0}, 1.0f)));
        }
        drag(path, 0, [=] {
            Placement expected = *start;
            expected.rotateAboutPlateAxis(2, 45.0);
            c->near(t->rotX(), expected.rotationDeg.x, QStringLiteral("ring Z: rot X"), 1.5);
            c->near(t->rotY(), expected.rotationDeg.y, QStringLiteral("ring Z: rot Y"), 1.5);
            c->near(t->rotZ(), expected.rotationDeg.z, QStringLiteral("ring Z: rot Z"), 1.5);
            // The model turned in place: its anchor point (where the gizmo sits) did not move in XY, and the
            // gizmo is still drawn there.
            const Vec3d a = t->gizmoAnchor();
            const double moved = std::hypot(a.x - startAnchor->x, a.y - startAnchor->y);
            c->expect(moved < 0.05,
                      QStringLiteral("ring Z turns around a fixed point (moved %1 mm)").arg(moved));
            const Vec3 g = viewport->gizmoCenter();
            c->expect(std::hypot(g.x - startAnchor->x, g.y - startAnchor->y) < 0.05,
                      QStringLiteral("gizmo stays at the turning point"));
            later(100);
        });
    });
    // 4. Uniform scale: drag the center handle to twice its distance.
    steps->push_back([=] {
        t->setGizmoMode(3);
        t->setProportional(true);
        *start = t->placement();
        later(200);
    });
    steps->push_back([=] {
        const QPointF cpx = px(viewport->gizmoCenter());
        drag(lerpPath(cpx + QPointF(8, 0), cpx + QPointF(16, 0), 4), 0, [=] {
            c->near(t->scaleX(), start->scale.x * 200.0, QStringLiteral("uniform scale X"), 1.0);
            c->near(t->scaleZ(), start->scale.z * 200.0, QStringLiteral("uniform scale Z"), 1.0);
            scene->undo();
            c->near(t->scaleX(), start->scale.x * 100.0, QStringLiteral("undo scale"), 1e-6);
            later(100);
        });
    });
    // 5. Body drag with the move gizmo: press on the model away from the handles.
    steps->push_back([=] {
        t->setGizmoMode(1);
        *start = t->placement();
        later(300);
    });
    steps->push_back([=] {
        const QPointF cpx = px(viewport->gizmoCenter());
        QPointF grab = cpx;
        for (const QPointF off : {QPointF(-25, 30), QPointF(-30, -10), QPointF(30, 40), QPointF(-40, 40)}) {
            const QPointF p = cpx + off;
            if (hitTest(GizmoMode::Move, viewport->gizmoView(), viewport->gizmoCenter(),
                        {float(p.x()), float(p.y())}, t->keepOnPlate()) == GizmoHandle::None) {
                grab = p;
                break;
            }
        }
        c->expect(grab != cpx, QStringLiteral("found a body point without a handle"));
        mouse(QEvent::MouseButtonPress, grab, Qt::LeftButton, Qt::LeftButton);
        QTimer::singleShot(400, viewport, [=] { // let the body pick answer
            c->expect(viewport->gizmoDragging(), QStringLiteral("press on the model body starts a drag"));
            drag(lerpPath(grab, grab + QPointF(60, 0), 4), 0, [=] {
                const double moved = std::hypot(t->posX() - start->position.x, t->posY() - start->position.y);
                c->expect(moved > 5.0, QStringLiteral("body drag moved the model (%1 mm)").arg(moved));
                c->near(t->posZ(), start->effectiveElevation(), QStringLiteral("body drag keeps Z"), 1e-6);
                later(100);
            });
        });
    });
    // 6. Screenshot with the move gizmo and a highlighted handle; no vertex upload happened.
    steps->push_back([=] {
        QHoverEvent hover(QEvent::HoverMove, viewport->mapToScene(px(axisPoint({1, 0, 0}, 0.6f))),
                          window->mapToGlobal(viewport->mapToScene(px(axisPoint({1, 0, 0}, 0.6f)))),
                          QPointF());
        QCoreApplication::sendEvent(window, &hover);
        c->expect(viewport->vertexUploads() == *uploads, QStringLiteral("no vertex upload during drags"));
        QTimer::singleShot(300, viewport, [=] {
            c->expect(window->grabWindow().save(screenshot), QStringLiteral("screenshot saved"));
            (*next)();
        });
    });
    (*next)();
}

void runPrinterSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                        PrinterController* printers, const QString& screenshot)
{
    auto c = std::make_shared<Checker>();
    auto steps = std::make_shared<std::vector<std::function<void()>>>();
    auto next = std::make_shared<std::function<void()>>();
    auto shot = std::make_shared<QImage>();
    auto finish = [=] {
        const bool saved = !shot->isNull() && shot->save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-printers: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-printers:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, viewport, [next] { (*next)(); }); };
    auto uploads = std::make_shared<quint64>(0);
    auto frames = std::make_shared<qint64>(0);
    auto tinyId = std::make_shared<QString>();
    auto manager = [=]() -> QObject* {
        auto* loader = window->findChild<QObject*>(QStringLiteral("printerManagerLoader"));
        return loader ? loader->property("item").value<QObject*>() : nullptr;
    };
    auto outOfVolume = [=] {
        const auto& objs = scene->scene().objects();
        return !objs.empty() && scene->scene().violations(objs.front().id) != resintinker::core::kInsideVolume;
    };

    steps->push_back([=] {
        auto* poll = new QTimer(viewport);
        auto deadline = std::make_shared<QElapsedTimer>();
        deadline->start();
        QObject::connect(poll, &QTimer::timeout, viewport, [=] {
            if (viewport->hasModel() && viewport->lastLoadMs() > 0) {
                poll->stop();
                poll->deleteLater();
                later(300);
            } else if (deadline->elapsed() > waitMs(30000)) {
                poll->stop();
                c->expect(false, QStringLiteral("model not loaded within 30 s"));
                finish();
            }
        });
        poll->start(100);
    });
    // 1. A small printer, created by duplicating the built-in one.
    steps->push_back([=] {
        const auto builtins = qsizetype(resintinker::core::builtinPrinters().size());
        c->expect(printers->profiles().size() == builtins, QStringLiteral("only the built-in profiles at start"));
        // Built-in Anycubic family: Mono 4K tested, the others experimental; formats with their printers.
        int experimental = 0;
        for (const QVariant& v : printers->profiles()) {
            const QVariantMap m = v.toMap();
            experimental += m.value("experimental").toBool() ? 1 : 0;
            if (m.value("id").toString() == resintinker::settings::PrinterProfileStore::defaultId()) {
                c->expect(!m.value("experimental").toBool(), QStringLiteral("Mono 4K is not experimental"));
            }
        }
        c->expect(experimental == builtins - 1, QStringLiteral("other built-ins experimental (%1)").arg(experimental));
        bool pm3n = false;
        for (const QVariant& v : printers->formatInfos()) {
            const QVariantMap m = v.toMap();
            if (m.value("id").toString() == QStringLiteral("pm3n")) {
                pm3n = m.value("label").toString().contains(QStringLiteral("Photon Mono 2")) &&
                       m.value("defaultVersion").toInt() == 517;
            }
        }
        c->expect(pm3n, QStringLiteral("format list names the printers (pm3n — Photon Mono 2, v517)"));
        // Top-bar list: vendor heading first, models under it, the popup as wide as the longest entry.
        if (QObject* sel = window->findChild<QObject*>(QStringLiteral("printerSelector"))) {
            const QVariantList items = sel->property("model").toList();
            const QVariantMap first = items.value(0).toMap(), second = items.value(1).toMap();
            const bool mono4k = std::any_of(items.begin(), items.end(), [](const QVariant& v) {
                return v.toMap().value("label").toString() == QStringLiteral("Photon Mono 4K");
            });
            c->expect(first.value("header").toBool() && first.value("label").toString() == QStringLiteral("Anycubic") &&
                          !second.value("header").toBool() && mono4k,
                      QStringLiteral("list grouped by vendor (%1, %2)")
                          .arg(first.value("label").toString(), second.value("label").toString()));
            auto* popup = sel->property("popup").value<QObject*>();
            c->expect(popup && popup->property("width").toReal() >= sel->property("listWidth").toReal() - 0.5,
                      QStringLiteral("list as wide as its longest entry"));
            if (popup) {
                QMetaObject::invokeMethod(popup, "open");
            }
            c->expect(popup && std::abs(popup->property("x").toReal() + popup->property("width").toReal() -
                                        sel->property("width").toReal()) < 0.5,
                      QStringLiteral("list right-aligned with the selector (grows to the left): x %1, width %2, selector %3")
                          .arg(popup ? popup->property("x").toReal() : -1)
                          .arg(popup ? popup->property("width").toReal() : -1)
                          .arg(sel->property("width").toReal()));
            if (popup) {
                QMetaObject::invokeMethod(popup, "close");
            }
        } else {
            c->expect(false, QStringLiteral("printer selector found"));
        }
        c->expect(!outOfVolume(), QStringLiteral("model fits the Mono 4K"));
        const QVariantMap dup = printers->duplicate(printers->currentId());
        c->expect(dup.value("ok").toBool(),
                  QStringLiteral("duplicate: %1").arg(dup.value("error").toString()));
        *tinyId = dup.value("id").toString();
        QVariantMap fields = printers->profile(*tinyId);
        fields["name"] = QStringLiteral("Tiny");
        fields["screenWidthMm"] = QStringLiteral("60");
        fields["screenDepthMm"] = QStringLiteral("40,5"); // decimal comma
        fields["buildHeightMm"] = 50;
        const QVariantMap saved = printers->save(*tinyId, fields);
        c->expect(saved.value("ok").toBool(),
                  QStringLiteral("save Tiny: %1").arg(saved.value("error").toString()));
        c->expect(QFileInfo::exists(printers->directory() + QStringLiteral("/tiny.json")) ||
                      QDir(printers->directory()).entryList({QStringLiteral("*.json")}).size() == 1,
                  QStringLiteral("profile file written"));
        *uploads = viewport->vertexUploads();
        later(100);
    });
    // 2. Switch: immediate, plate and volume follow, models stay, no vertex upload.
    steps->push_back([=] {
        const auto before = scene->scene().objects().front().placement;
        QElapsedTimer t;
        t.start();
        printers->select(*tinyId);
        const double ms = static_cast<double>(t.nsecsElapsed()) / 1e6;
        qInfo("self-test-printers: switch took %.3f ms", ms);
        c->timing(ms < 16.0, QStringLiteral("switch within a frame (%1 ms)").arg(ms));
        c->near(scene->scene().volume().width, 60, QStringLiteral("scene volume width"));
        c->near(scene->scene().volume().depth, 40.5, QStringLiteral("scene volume depth"));
        c->near(viewport->plateVolume().height, 50, QStringLiteral("viewport plate height"));
        c->expect(outOfVolume(), QStringLiteral("model no longer fits"));
        c->expect(scene->scene().objects().front().placement == before, QStringLiteral("model not moved"));
        c->expect(Preferences::instance()->currentPrinter() == *tinyId, QStringLiteral("choice remembered"));
        *frames = viewport->frameCount();
        later(400);
    });
    steps->push_back([=] {
        c->expect(viewport->frameCount() > *frames, QStringLiteral("a frame was rendered after switching"));
        c->expect(viewport->vertexUploads() == *uploads, QStringLiteral("no vertex upload when switching"));
        QMetaObject::invokeMethod(window, "openPrinterManager");
        later(500);
    });
    // 3. Manager: invalid value is refused with a field error; revert clears the edit.
    steps->push_back([=] {
        QObject* m = manager();
        c->expect(m != nullptr, QStringLiteral("manager opened"));
        if (!m) {
            finish();
            return;
        }
        c->expect(m->property("selectedId").toString() == *tinyId,
                  QStringLiteral("manager shows the current printer"));
        QMetaObject::invokeMethod(m, "setField", Q_ARG(QVariant, QStringLiteral("resolutionX")),
                                  Q_ARG(QVariant, QStringLiteral("0")));
        c->expect(m->property("dirty").toBool(), QStringLiteral("edit makes the profile dirty"));
        QVariant ok;
        QMetaObject::invokeMethod(m, "save", Q_RETURN_ARG(QVariant, ok));
        c->expect(!ok.toBool(), QStringLiteral("invalid resolution refused"));
        c->expect(m->property("fieldErrors").toMap().contains(QStringLiteral("resolutionX")),
                  QStringLiteral("resolution field marked"));
        c->expect(printers->current().resolutionX == 3840, QStringLiteral("stored profile unchanged"));
        later(300);
    });
    steps->push_back([=] {
        QObject* m = manager();
        if (auto* w = qobject_cast<QQuickWindow*>(m)) {
            *shot = w->grabWindow();
        }
        QMetaObject::invokeMethod(m, "revert");
        c->expect(!m->property("dirty").toBool(), QStringLiteral("revert clears the edit"));
        // 4. PrusaSlicer export and import round trip.
        const QString ini = printers->directory() + QStringLiteral("/../tiny.ini");
        const QVariantMap ex = printers->exportPrusa(*tinyId, QUrl::fromLocalFile(ini));
        c->expect(ex.value("ok").toBool(), QStringLiteral("export: %1").arg(ex.value("error").toString()));
        const QVariantMap im = printers->importPrusa(QUrl::fromLocalFile(ini));
        c->expect(im.value("ok").toBool(), QStringLiteral("import: %1").arg(im.value("error").toString()));
        const QStringList ids = im.value("ids").toStringList();
        if (!ids.isEmpty()) {
            const QVariantMap a = printers->profile(*tinyId), b = printers->profile(ids.front());
            c->expect(b.value("name").toString() == QStringLiteral("Tiny (2)"),
                      QStringLiteral("imported name made unique"));
            for (const char* k : {"resolutionX", "resolutionY", "screenWidthMm", "screenDepthMm",
                                  "buildHeightMm", "outputFormat", "vendor", "mirrorX", "portrait"}) {
                c->expect(a.value(k) == b.value(k),
                          QStringLiteral("round trip keeps %1").arg(QLatin1String(k)));
            }
        }
        c->expect(printers->profiles().size() == qsizetype(resintinker::core::builtinPrinters().size()) + 2,
                  QStringLiteral("two user profiles listed"));
        // File version: a supported one is kept, one the format does not have is refused on the field.
        const QVariantMap v516 = printers->save(*tinyId, {{QStringLiteral("formatVersion"), 516}});
        c->expect(v516.value("ok").toBool() && printers->current().formatVersion == 516,
                  QStringLiteral("file version 516 saved: %1").arg(v516.value("error").toString()));
        const QVariantMap v518 = printers->save(*tinyId, {{QStringLiteral("formatVersion"), 518}});
        c->expect(!v518.value("ok").toBool() &&
                      v518.value("fieldErrors").toMap().contains(QStringLiteral("formatVersion")),
                  QStringLiteral("file version 518 refused for pwma"));
        if (QObject* mgr = manager()) {
            c->expect(mgr->findChild<QObject*>(QStringLiteral("versionCombo")) != nullptr,
                      QStringLiteral("manager shows the file version"));
            c->expect(mgr->findChild<QObject*>(QStringLiteral("printerSplit")) != nullptr,
                      QStringLiteral("profile list width adjustable (split view)"));
        }
        // Unsupported resin options: saved with the profile, reported for the current printer.
        c->expect(printers->currentId() == *tinyId, QStringLiteral("tiny printer current"));
        // The replacement is part of the printer profile.
        const QVariantMap un = printers->save(
            *tinyId, {{QStringLiteral("unsupported"),
                       QVariantMap{{QStringLiteral("bottomLiftSpeedMmS"), QStringLiteral("normalLiftSpeedMmS")},
                                   {QStringLiteral("bottomLift2SpeedMmS"), QString()}}}});
        c->expect(un.value("ok").toBool() &&
                      printers->unsupported() == QStringList{QStringLiteral("bottomLift2SpeedMmS"),
                                                             QStringLiteral("bottomLiftSpeedMmS")},
                  QStringLiteral("unsupported options saved (%1)").arg(printers->unsupported().join(u',')));
        c->expect(printers->profile(*tinyId).value(QStringLiteral("unsupported")).toMap()
                          .value(QStringLiteral("bottomLiftSpeedMmS")) == QStringLiteral("normalLiftSpeedMmS"),
                  QStringLiteral("replacement stored with the profile"));
        c->expect(!printers->unsupportedHint(QStringLiteral("bottomLift2SpeedMmS")).contains(QStringLiteral("instead")),
                  QStringLiteral("no replacement named when there is none"));
        c->expect(printers->unsupportedHint(QStringLiteral("bottomLiftSpeedMmS"))
                      .contains(QStringLiteral("Normal layers › Lift speed")),
                  QStringLiteral("hint names the fallback: %1")
                      .arg(printers->unsupportedHint(QStringLiteral("bottomLiftSpeedMmS"))));
        c->expect(printers->unsupportedHint(QStringLiteral("bottomExposureS")).isEmpty(),
                  QStringLiteral("no hint for a supported option"));
        if (auto* managerWindow = window->findChild<QQuickWindow*>(QStringLiteral("printerManager"))) {
            c->expect(managerWindow->findChild<QObject*>(QStringLiteral("unsupportedOptions")) != nullptr,
                      QStringLiteral("manager shows the unsupported options"));
        }
        // 5. Deleting the current profile falls back to the built-in one.
        const QVariantMap rm = printers->remove(*tinyId);
        c->expect(rm.value("ok").toBool(), QStringLiteral("delete: %1").arg(rm.value("error").toString()));
        c->expect(printers->currentId() == resintinker::settings::PrinterProfileStore::defaultId(),
                  QStringLiteral("current falls back to the built-in printer"));
        c->near(scene->scene().volume().width, 134.4, QStringLiteral("volume back to Mono 4K"));
        c->expect(!outOfVolume(), QStringLiteral("model fits again"));
        later(200);
    });
    (*next)();
}

void runResinSelfTest(QQuickWindow* window, PrinterController* printers, ResinController* resins,
                      const QString& screenshot)
{
    auto c = std::make_shared<Checker>();
    auto steps = std::make_shared<std::vector<std::function<void()>>>();
    auto next = std::make_shared<std::function<void()>>();
    auto shot = std::make_shared<QImage>();
    auto finish = [=] {
        const bool saved = !shot->isNull() && shot->save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-resins: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-resins:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto greyId = std::make_shared<QString>();
    auto exposure = [=] { return resins->values().value(QStringLiteral("normalExposureS")).toDouble(); };
    auto firstProfileId = [=] {
        return resins->profiles().value(0).toMap().value(QStringLiteral("id")).toString();
    };
    const QString builtin = resintinker::settings::ResinProfileStore::defaultId();

    // 1. Slice mode is available without models; edit the built-in resin without saving.
    steps->push_back([=] {
        window->setProperty("mode", QStringLiteral("slice"));
        later(300);
    });
    steps->push_back([=] {
        auto* panel = window->findChild<QQuickItem*>(QStringLiteral("slicePanel"));
        c->expect(panel && panel->isVisible() && panel->isEnabled(),
                  QStringLiteral("Slice panel shown and enabled"));
        c->expect(resins->currentId() == builtin, QStringLiteral("built-in resin is current"));
        c->expect(resins->tunedForPrinter(), QStringLiteral("built-in resin is tuned for the Mono 4K"));
        c->expect(resins->setField(QStringLiteral("normalExposureS"), 2.2), QStringLiteral("edit accepted"));
        c->near(exposure(), 2.2, QStringLiteral("session exposure"));
        c->near(resins->effective().normalExposureS, 2.2, QStringLiteral("effective profile"));
        c->expect(resins->modified() && resins->modifiedFields().contains(QStringLiteral("normalExposureS")),
                  QStringLiteral("field marked, profile modified"));
        // 2. Invalid edit refused; the previous value stays.
        c->expect(!resins->setField(QStringLiteral("normalExposureS"), 0), QStringLiteral("0 s refused"));
        c->expect(resins->fieldErrors().contains(QStringLiteral("normalExposureS")),
                  QStringLiteral("field error shown"));
        c->near(exposure(), 2.2, QStringLiteral("previous value kept"));
        c->expect(resins->setField(QStringLiteral("normalExposureS"), 2.2), QStringLiteral("error cleared"));
        later(300);
    });
    // 3. Save as: new current profile with the edits; the built-in one is unchanged.
    steps->push_back([=] {
        const QVariantMap r = resins->saveAs(QStringLiteral("My grey"));
        c->expect(r.value("ok").toBool(), QStringLiteral("save as: %1").arg(r.value("error").toString()));
        *greyId = resins->currentId();
        c->expect(*greyId != builtin && resins->currentName() == QStringLiteral("My grey"),
                  QStringLiteral("new resin current"));
        c->expect(!resins->modified(), QStringLiteral("nothing pending after save as"));
        c->near(exposure(), 2.2, QStringLiteral("saved exposure"));
        c->expect(QFileInfo::exists(resins->fileOf(*greyId)), QStringLiteral("profile file written"));
        resins->select(builtin);
        c->near(exposure(), 2.5, QStringLiteral("built-in unchanged"));
        c->expect(!resins->modified(), QStringLiteral("built-in edits moved into the new profile"));
        resins->select(*greyId);
        // 4. Best for another printer: listed after the tuned resins, hint shown.
        resins->setField(QStringLiteral("bestFor"), QStringList{QStringLiteral("Other printer")});
        const QVariantMap s = resins->save();
        c->expect(s.value("ok").toBool(), QStringLiteral("save: %1").arg(s.value("error").toString()));
        c->expect(firstProfileId() == builtin, QStringLiteral("tuned resin listed first"));
        c->expect(!resins->tunedForPrinter(), QStringLiteral("not tuned for the Mono 4K"));
        later(300);
    });
    steps->push_back([=] {
        auto* hint = window->findChild<QQuickItem*>(QStringLiteral("notTunedHint"));
        c->expect(hint && hint->isVisible(), QStringLiteral("not-tuned hint visible"));
        // 5. Switching the printer re-sorts the list.
        const QVariantMap dup = printers->duplicate(printers->currentId());
        QVariantMap fields = printers->profile(dup.value("id").toString());
        fields["name"] = QStringLiteral("Other printer");
        printers->save(dup.value("id").toString(), fields);
        printers->select(dup.value("id").toString());
        c->expect(firstProfileId() == *greyId, QStringLiteral("list re-sorted for the other printer"));
        c->expect(resins->tunedForPrinter(), QStringLiteral("tuned for the other printer"));
        printers->select(resintinker::settings::PrinterProfileStore::defaultId());
        // 6. Pending edits are kept per profile and persisted in the settings file.
        resins->setField(QStringLiteral("bottomLayers"), 4);
        resins->select(builtin);
        c->expect(!resins->modified(), QStringLiteral("other profile has no pending edits"));
        resins->select(*greyId);
        c->expect(resins->modifiedFields() == QStringList{QStringLiteral("bottomLayers")},
                  QStringLiteral("pending edit restored when selected again"));
        resintinker::settings::SettingsStore file(Preferences::instance()->fileName());
        c->expect(file.loadState(QStringLiteral("resin/current")) == *greyId,
                  QStringLiteral("current resin persisted"));
        c->expect(file.loadState(QStringLiteral("resin/pending/") + *greyId)
                      .contains(QStringLiteral("bottomLayers")),
                  QStringLiteral("pending edit persisted"));
        later(400);
    });
    steps->push_back([=] {
        *shot = window->grabWindow();
        // 7. PrusaSlicer import (materials with motion values in the notes).
        const QString ini =
            QFileInfo(resins->fileOf(*greyId)).absolutePath() + QStringLiteral("/../anycubic.ini");
        QFile f(ini);
        if (f.open(QIODevice::WriteOnly)) {
            f.write("[sla_material:*common*]\nexposure_time = 7\ninitial_layer_height = 0.05\n"
                    "material_notes = LIFT_DISTANCE=8.0\\nLIFT_SPEED=2.5\\nANTIALIASING=1\n"
                    "[sla_material:Generic Blue Resin @MONO 0.05]\ninherits = *common*\nexposure_time = 2.5\n"
                    "initial_exposure_time = 40\n");
            f.close();
        }
        const QVariantMap im = resins->importPrusa(QUrl::fromLocalFile(ini));
        c->expect(im.value("ok").toBool() && im.value("ids").toStringList().size() == 1,
                  QStringLiteral("import: %1").arg(im.value("error").toString()));
        // 8. Deleting the current resin falls back to the built-in one.
        const QVariantMap rm = resins->remove(*greyId);
        c->expect(rm.value("ok").toBool(), QStringLiteral("delete: %1").arg(rm.value("error").toString()));
        c->expect(resins->currentId() == builtin,
                  QStringLiteral("built-in resin after deleting the current one"));
        c->expect(resins->profiles().size() == 2, QStringLiteral("built-in + imported resin listed"));
        later(100);
    });
    // Unsupported option on the built-in Photon Mono 4K: shown disabled with a tooltip; supported ones stay enabled.
    steps->push_back([=] {
        printers->select(resintinker::settings::PrinterProfileStore::defaultId());
        later(200);
    });
    steps->push_back([=] {
        auto* bottomOff = window->findChild<QQuickItem*>(QStringLiteral("param_bottomLightOffS"));
        auto* normalOff = window->findChild<QQuickItem*>(QStringLiteral("param_normalLightOffS"));
        c->expect(bottomOff && bottomOff->isVisible() && !bottomOff->isEnabled(),
                  QStringLiteral("bottom light-off delay shown disabled on the Mono 4K"));
        c->expect(normalOff && normalOff->isEnabled(), QStringLiteral("normal light-off delay enabled"));
        const QString hint = printers->unsupportedHint(QStringLiteral("bottomLightOffS"));
        c->expect(hint.contains(QStringLiteral("does not support")) &&
                      hint.contains(QStringLiteral("Normal layers › Light-off delay")),
                  QStringLiteral("tooltip: %1").arg(hint));
        auto* row = window->findChild<QQuickItem*>(QStringLiteral("row_bottomLightOffS"));
        c->expect(row != nullptr, QStringLiteral("row with the tooltip"));
        // Two-stage motion: the retract heights 2 mirror the lift on the Mono 4K (disabled); the other new rows are
        // there and enabled; Motion is gone (its retract speed is in Normal layers).
        for (const char* k : {"bottomRetract2HeightMm", "normalRetract2HeightMm"}) {
            auto* f = window->findChild<QQuickItem*>(QStringLiteral("param_%1").arg(QLatin1String(k)));
            c->expect(f && f->isVisible() && !f->isEnabled(), QStringLiteral("%1 disabled on the Mono 4K").arg(QLatin1String(k)));
        }
        for (const char* k : {"bottomLift2HeightMm", "bottomLift2SpeedMmS", "bottomRetractSpeedMmS",
                              "bottomRetract2SpeedMmS", "normalLift2HeightMm", "normalLift2SpeedMmS",
                              "retractSpeedMmS", "retract2SpeedMmS"}) {
            auto* f = window->findChild<QQuickItem*>(QStringLiteral("param_%1").arg(QLatin1String(k)));
            c->expect(f && f->isVisible() && f->isEnabled(), QStringLiteral("%1 shown and enabled").arg(QLatin1String(k)));
        }
        c->expect(printers->unsupportedHint(QStringLiteral("normalRetract2HeightMm"))
                      .contains(QStringLiteral("Normal layers › Lift height")),
                  QStringLiteral("retract mirror hint: %1").arg(printers->unsupportedHint(QStringLiteral("normalRetract2HeightMm"))));
        later(100);
    });
    // Display units: mm/min and inches in fields; typed values are stored in mm/s and mm; the profile is unchanged.
    steps->push_back([=] {
        auto* prefs = Preferences::instance();
        resins->setField(QStringLiteral("normalLiftSpeedMmS"), 2.0);
        prefs->setSpeedUnit(1);
        prefs->setLengthUnit(1);
        later(100);
    });
    steps->push_back([=] {
        auto* prefs = Preferences::instance();
        auto type = [](QQuickItem* f, const QString& text) {
            f->setProperty("editingText", true);
            f->setProperty("text", text);
            QMetaObject::invokeMethod(f, "commit");
        };
        auto* speed = window->findChild<QQuickItem*>(QStringLiteral("param_normalLiftSpeedMmS"));
        c->expect(speed && speed->property("text").toString() == QStringLiteral("120"),
                  QStringLiteral("2 mm/s shown as 120 mm/min (%1)").arg(speed ? speed->property("text").toString() : QString()));
        if (speed) {
            type(speed, QStringLiteral("90"));
        }
        c->expect(std::abs(resins->values().value(QStringLiteral("normalLiftSpeedMmS")).toDouble() - 1.5) < 1e-9,
                  QStringLiteral("typed 90 mm/min stored as 1.5 mm/s (%1)")
                      .arg(resins->values().value(QStringLiteral("normalLiftSpeedMmS")).toDouble()));
        auto* height = window->findChild<QQuickItem*>(QStringLiteral("param_normalLiftHeightMm"));
        const double liftMm = resins->values().value(QStringLiteral("normalLiftHeightMm")).toDouble();
        c->expect(height && std::abs(height->property("text").toString().toDouble() - liftMm) < 1e-6,
                  QStringLiteral("lift height stays in mm with inches chosen"));
        auto* spacing = window->findChild<QQuickItem*>(QStringLiteral("arrangeSpacing"));
        const double before = prefs->modelSpacing();
        c->expect(spacing && std::abs(spacing->property("text").toString().toDouble() - before / 25.4) < 0.001,
                  QStringLiteral("spacing %1 mm shown in inches (%2)")
                      .arg(before)
                      .arg(spacing ? spacing->property("text").toString() : QString()));
        if (spacing) {
            type(spacing, QStringLiteral("0.5"));
        }
        c->expect(std::abs(prefs->modelSpacing() - 12.7) < 1e-9,
                  QStringLiteral("typed 0.5 in stored as 12.7 mm (%1)").arg(prefs->modelSpacing()));
        prefs->saveModelSpacing(before);
        resins->resetField(QStringLiteral("normalLiftSpeedMmS"));
        prefs->revert(); // back to mm and mm/s
        c->expect(prefs->lengthUnit() == 0 && prefs->speedUnit() == 0, QStringLiteral("units reverted"));
        later(100);
    });
    QTimer::singleShot(500, window, [next] { (*next)(); });
}

void runSliceSelfTest(QQuickWindow* window, SceneController* scene, TransformController* transform,
                      ResinController* resins, SliceController* slicing, const QString& screenshot)
{
    auto c = std::make_shared<Checker>();
    auto steps = std::make_shared<std::vector<std::function<void()>>>();
    auto next = std::make_shared<std::function<void()>>();
    auto shot = std::make_shared<QImage>();
    auto finish = [=] {
        const bool saved = !shot->isNull() && shot->save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-slice: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-slice:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    // Waits (polling) until slicing is idle, then continues; fails after `timeoutMs`.
    auto whenIdle = [=](int timeoutMs) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (!slicing->busy()) {
                (*next)();
                return;
            }
            if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, QStringLiteral("slicing finished within %1 ms").arg(timeoutMs));
                finish();
                return;
            }
            QTimer::singleShot(20, window, [poll] { (*poll)(); });
        };
        (*poll)();
    };
    auto printSeconds = std::make_shared<double>(0);

    steps->push_back([=] {
        window->setProperty("mode", QStringLiteral("slice"));
        c->expect(scene->count() == 1, QStringLiteral("one model loaded"));
#if !defined(NDEBUG) || defined(RESINTINKER_SANITIZERS_BUILD)
        // Debug/sanitizer builds are ~20× slower: coarser layers keep the test short (same code paths).
        resins->setField(QStringLiteral("layerHeightMm"), 0.2);
        resins->setField(QStringLiteral("antiAliasing"), 2);
        const QVariantMap saved = resins->saveAs(QStringLiteral("Test coarse"));
        c->expect(saved.value("ok").toBool(), QStringLiteral("coarse test resin"));
#endif
        slicing->slice();
        c->expect(slicing->busy(), QStringLiteral("slicing runs in the background"));
        whenIdle(80000);
    });
    // Layer count and the middle layer's area (sphere of radius r on the plate: z in [0, 2r]).
    steps->push_back([=] {
        c->expect(slicing->hasResult() && !slicing->outdated(),
                  QStringLiteral("result available, up to date"));
        const auto r = slicing->result();
        const auto& bounds = scene->worldTransform(scene->scene().objects().front()).bounds;
        const double height = bounds.max.z - bounds.min.z;
        const double radius = height / 2;
        const int expectedLayers = int(std::ceil(height / resins->effective().layerHeightMm - 1e-6));
        c->expect(
            slicing->layerCount() == expectedLayers,
            QStringLiteral("layer count %1 (expected %2)").arg(slicing->layerCount()).arg(expectedLayers));
        const int mid = slicing->layerCount() / 2;
        const double z = (mid + 0.5) * r->layerHeightMm - radius;
        const double expected = M_PI * (radius * radius - z * z);
        const double area = slicing->layerInfo(mid).value(QStringLiteral("areaMm2")).toDouble();
        c->expect(std::abs(area - expected) < expected * 0.02,
                  QStringLiteral("middle layer area %1 mm² (analytic %2)").arg(area).arg(expected));
        *printSeconds = slicing->stats().value(QStringLiteral("printSeconds")).toDouble();
        c->expect(*printSeconds > 0, QStringLiteral("print time estimated"));
        qInfo("self-test-slice: %d layers in %.2f s, middle area %.1f mm² (analytic %.1f)",
              slicing->layerCount(), r->seconds, area, expected);
        // Layer preview (a 3D clip set before it must come back after it).
        if (auto* vp = window->findChild<ViewportItem*>(QStringLiteral("viewport"))) {
            vp->setClipLayers(0, vp->layerCount() / 2);
        }
        slicing->setPreviewActive(true);
        slicing->setCurrentLayer(mid);
        later(400);
    });
    steps->push_back([=] {
        auto* preview = window->findChild<QQuickItem*>(QStringLiteral("layerPreview"));
        c->expect(preview && preview->isVisible(), QStringLiteral("layer preview visible"));
        if (preview) {
            int center = -1;
            double ms = 0;
            QMetaObject::invokeMethod(preview, "pixelAt", Q_RETURN_ARG(int, center),
                                      Q_ARG(int, slicing->result()->width / 2),
                                      Q_ARG(int, slicing->result()->height / 2));
            QMetaObject::invokeMethod(preview, "lastDecodeMs", Q_RETURN_ARG(double, ms));
            c->expect(center == 255, QStringLiteral("preview shows the lit middle (%1)").arg(center));
            c->timing(ms < 50, QStringLiteral("layer decode %1 ms").arg(ms));
            qInfo("self-test-slice: preview decode %.2f ms", ms);
        }
        // One layer slider: the viewport's slider in single mode; the panel's slider is gone.
        c->expect(window->findChild<QQuickItem*>(QStringLiteral("layerSlider")) == nullptr,
                  QStringLiteral("no layer slider in the panel"));
        auto* one = window->findChild<QQuickItem*>(QStringLiteral("previewLayerSlider"));
        c->expect(one && one->isVisible() && std::lround(one->property("value").toDouble()) == slicing->currentLayer(),
                  QStringLiteral("preview slider on the viewport edge at the current layer"));
        // Time to a layer: matches the timing model; shown in the slider label.
        const int layer10 = std::min(9, slicing->layerCount() - 1);
        // As the printer runs it (the Mono 4K has one light-off delay for all layers).
        const auto elapsed = resintinker::core::elapsedSeconds(
            resintinker::core::printerAdjusted(
                resins->effective(),
                resintinker::core::formats::effectivePrinter(PrinterController::instance()->current())),
            slicing->layerCount());
        const QVariantMap info = slicing->layerInfo(layer10);
        c->expect(std::abs(info.value(QStringLiteral("elapsedS")).toDouble() - elapsed[std::size_t(layer10)]) < 1e-6 &&
                      std::abs(info.value(QStringLiteral("totalS")).toDouble() - *printSeconds) < 1e-6,
                  QStringLiteral("time to layer 10: %1 s of %2 s")
                      .arg(info.value(QStringLiteral("elapsedS")).toDouble())
                      .arg(info.value(QStringLiteral("totalS")).toDouble()));
        auto* label = window->findChild<QQuickItem*>(QStringLiteral("previewLayerLabel"));
        const QString midText = slicing->layerInfo(slicing->currentLayer()).value(QStringLiteral("elapsedText")).toString();
        c->expect(label && !midText.isEmpty() && label->property("text").toString().contains(midText),
                  QStringLiteral("slider label shows the time (%1)").arg(label ? label->property("text").toString() : QString()));
        // The wheel over the slider steps one layer.
        if (one) {
            const int before = slicing->currentLayer();
            const QPointF p = one->mapToScene(QPointF(one->width() / 2, one->height() / 2));
            QWindowSystemInterface::handleWheelEvent(window, p, window->mapToGlobal(p), QPoint(), QPoint(0, 120));
            QWindowSystemInterface::flushWindowSystemEvents();
            c->expect(slicing->currentLayer() == before + 1,
                      QStringLiteral("wheel over the slider: layer %1 → %2").arg(before).arg(slicing->currentLayer()));
        }
        // Leaving the preview brings the 3D view's clip back unchanged.
        if (auto* vp = window->findChild<ViewportItem*>(QStringLiteral("viewport"))) {
            slicing->setPreviewActive(false);
            c->expect(vp->clipActive() && vp->clipHighLayer() == vp->layerCount() / 2,
                      QStringLiteral("3D clip kept across the preview"));
            vp->resetClip();
            slicing->setPreviewActive(true);
        }
        *shot = window->grabWindow();
        // Exposure change: result stays valid, statistics update.
        resins->setField(QStringLiteral("normalExposureS"), resins->effective().normalExposureS + 1.0);
        c->expect(!slicing->outdated(), QStringLiteral("exposure change keeps the result"));
        const double after = slicing->stats().value(QStringLiteral("printSeconds")).toDouble();
        c->expect(after > *printSeconds + slicing->layerCount() * 0.5, QStringLiteral("print time updated"));
        c->expect(std::abs(slicing->layerInfo(slicing->layerCount() - 1).value(QStringLiteral("elapsedS")).toDouble() -
                           after) < 1e-6,
                  QStringLiteral("time to the last layer follows the resin edit"));
        resins->reset();
        // Layer height change: outdated.
        resins->setField(QStringLiteral("layerHeightMm"), 0.1);
        c->expect(slicing->outdated(), QStringLiteral("layer height change makes the result outdated"));
        resins->reset();
        c->expect(!slicing->outdated(), QStringLiteral("back to the sliced settings: up to date again"));
        // Moving the model: outdated.
        scene->selectAll();
        later(100);
    });
    // Export (.pwma) and read the file back; a second lift stage on the normal layers goes into the file.
    steps->push_back([=] {
        resins->setField(QStringLiteral("normalLift2HeightMm"), 3.0);
        resins->setField(QStringLiteral("normalLift2SpeedMmS"), 6.0);
        c->expect(slicing->exportBlocker().isEmpty(),
                  QStringLiteral("export possible: %1").arg(slicing->exportBlocker()));
        const QString path = QFileInfo(screenshot).absolutePath() + QStringLiteral("/slice-export");
        QFile::remove(path + QStringLiteral(".pwma"));
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = QObject::connect(
            slicing, &SliceController::exportFinished, window, [=](bool ok, const QString& written) {
                QObject::disconnect(*conn);
                c->expect(ok && written.endsWith(QStringLiteral(".pwma")),
                          QStringLiteral("export finished: %1").arg(slicing->exportMessage()));
                QFile f(written);
                std::vector<std::uint8_t> data;
                if (f.open(QIODevice::ReadOnly)) {
                    const QByteArray all = f.readAll();
                    data.assign(all.begin(), all.end());
                }
                std::string err;
                const auto file = resintinker::core::anycubic::read(data, &err);
                c->expect(file.has_value(),
                          QStringLiteral("exported file reads back: %1").arg(QString::fromStdString(err)));
                if (file) {
                    c->expect(int(file->layers.size()) == slicing->layerCount(),
                              QStringLiteral("layer count in the file"));
                    c->expect(file->machineName == "Photon Mono 4K", QStringLiteral("machine name"));
                    c->expect(file->advancedMode && std::abs(file->normalLift2Height - 3.0f) < 1e-4f &&
                                  std::abs(file->normalLift2Speed - 6.0f) < 1e-4f &&
                                  std::abs(file->liftHeight - float(resins->values()
                                                                        .value(QStringLiteral("normalLiftHeightMm"))
                                                                        .toDouble() + 3.0)) < 1e-4f,
                              QStringLiteral("two-stage lift in the file (advanced %1, stage 2 %2 mm at %3 mm/s)")
                                  .arg(file->advancedMode)
                                  .arg(file->normalLift2Height)
                                  .arg(file->normalLift2Speed));
                    const auto img =
                        resintinker::core::anycubic::decodeLayer(*file, data, file->layers.size() / 2);
                    c->expect(
                        img && std::any_of(img->begin(), img->end(), [](std::uint8_t v) { return v == 255; }),
                        QStringLiteral("middle layer has lit pixels"));
                }
                c->expect(slicing->exportMessage().startsWith(QStringLiteral("Saved slice-export.pwma")),
                          QStringLiteral("export message: %1").arg(slicing->exportMessage()));
                qInfo("self-test-slice: exported %s", qPrintable(slicing->exportMessage()));
                resins->resetField(QStringLiteral("normalLift2HeightMm"));
                resins->resetField(QStringLiteral("normalLift2SpeedMmS"));
                later(100);
            });
        slicing->exportFile(QUrl::fromLocalFile(path)); // extension added by the controller
    });
    // Another family member: the built-in M5s writes .pm5s version 518.
    steps->push_back([=] {
        PrinterController* printers = PrinterController::instance();
        c->expect(slicing->outputFormatLabel().startsWith(QStringLiteral("pwma v")) &&
                      !slicing->outputExperimental(),
                  QStringLiteral("format label for the Mono 4K: %1").arg(slicing->outputFormatLabel()));
        printers->select(QStringLiteral("builtin:anycubic-photon-mono-m5s"));
        c->expect(slicing->outputFormatLabel() == QStringLiteral("pm5s v518") && slicing->outputExperimental(),
                  QStringLiteral("format label for the M5s: %1").arg(slicing->outputFormatLabel()));
        slicing->slice();
        whenIdle(120000);
    });
    steps->push_back([=] {
        const QString path = QFileInfo(screenshot).absolutePath() + QStringLiteral("/slice-export-m5s");
        QFile::remove(path + QStringLiteral(".pm5s"));
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = QObject::connect(
            slicing, &SliceController::exportFinished, window, [=](bool ok, const QString& written) {
                QObject::disconnect(*conn);
                c->expect(ok && written.endsWith(QStringLiteral(".pm5s")),
                          QStringLiteral("M5s export finished: %1").arg(slicing->exportMessage()));
                QFile f(written);
                std::vector<std::uint8_t> data;
                if (f.open(QIODevice::ReadOnly)) {
                    const QByteArray all = f.readAll();
                    data.assign(all.begin(), all.end());
                }
                std::string err;
                const auto file = resintinker::core::anycubic::read(data, &err);
                c->expect(file && file->version == 518 && file->machineName == "Photon Mono M5s" &&
                              int(file->layers.size()) == slicing->layerCount() &&
                              file->subLayers.size() == file->layers.size(),
                          QStringLiteral("pm5s reads back as version 518: %1").arg(QString::fromStdString(err)));
                // CTB: the Mars 2 Pro writes version 3, which has no second lift stage.
                PrinterController* pc = PrinterController::instance();
                pc->select(QStringLiteral("builtin:elegoo-mars-2-pro"));
                c->expect(slicing->outputFormatLabel() == QStringLiteral("ctb v3") && slicing->outputExperimental(),
                          QStringLiteral("format label for the Mars 2 Pro: %1").arg(slicing->outputFormatLabel()));
                c->expect(pc->unsupported().contains(QStringLiteral("normalLift2HeightMm")) &&
                              pc->unsupportedHint(QStringLiteral("normalLift2HeightMm"))
                                  .startsWith(QStringLiteral("CTB v3 files cannot store this")),
                          QStringLiteral("second lift stage greyed out on CTB v3: %1")
                              .arg(pc->unsupportedHint(QStringLiteral("normalLift2HeightMm"))));
                slicing->slice();
                whenIdle(120000);
            });
        slicing->exportFile(QUrl::fromLocalFile(path));
    });
    steps->push_back([=] {
        const QString path = QFileInfo(screenshot).absolutePath() + QStringLiteral("/slice-export-mars");
        QFile::remove(path + QStringLiteral(".ctb"));
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = QObject::connect(
            slicing, &SliceController::exportFinished, window, [=](bool ok, const QString& written) {
                QObject::disconnect(*conn);
                c->expect(ok && written.endsWith(QStringLiteral(".ctb")),
                          QStringLiteral("CTB export finished: %1").arg(slicing->exportMessage()));
                QFile f(written);
                std::vector<std::uint8_t> data;
                if (f.open(QIODevice::ReadOnly)) {
                    const QByteArray all = f.readAll();
                    data.assign(all.begin(), all.end());
                }
                std::string err;
                const auto file = resintinker::core::ctb::read(data, &err);
                c->expect(file && file->version == 3 && file->machineName == "Elegoo Mars 2 Pro" &&
                              int(file->layers.size()) == slicing->layerCount() && file->encryptionKey == 0 &&
                              resintinker::core::ctb::decodeLayer(*file, data, file->layers.size() / 2).has_value(),
                          QStringLiteral("ctb reads back as version 3: %1").arg(QString::fromStdString(err)));
                PrinterController::instance()->select(resintinker::settings::PrinterProfileStore::defaultId());
                slicing->slice();
                whenIdle(120000);
            });
        slicing->exportFile(QUrl::fromLocalFile(path));
    });
#ifndef Q_OS_WIN
    // Open in UVtools with a fake "UVtools" (a script recording its argument) and an isolated cache folder.
    auto uvDir = std::make_shared<QString>(QFileInfo(screenshot).absolutePath() + QStringLiteral("/uvtools-test"));
    steps->push_back([=] {
        QDir(*uvDir).removeRecursively();
        QDir().mkpath(*uvDir + QStringLiteral("/cache"));
        slicing->setUvtoolsCacheDir(*uvDir + QStringLiteral("/cache"));
        Preferences* prefs = Preferences::instance();
        prefs->setUvtoolsPath(*uvDir + QStringLiteral("/missing-uvtools"));
        c->expect(prefs->uvtoolsFound().isEmpty(), QStringLiteral("a missing path is not found"));
        slicing->openInUvtools();
        c->expect(slicing->uvtoolsMissing() && !slicing->exporting() &&
                      slicing->exportMessage().startsWith(QStringLiteral("UVtools was not found")),
                  QStringLiteral("not found message: %1").arg(slicing->exportMessage()));
        c->expect(QDir(*uvDir + QStringLiteral("/cache")).isEmpty(), QStringLiteral("nothing written when not found"));
        const QString script = *uvDir + QStringLiteral("/fake-uvtools");
        QFile f(script);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(QStringLiteral("#!/bin/sh\necho \"$1\" >> '%1/args.log'\n").arg(*uvDir).toUtf8());
            f.close();
        }
        f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        prefs->setUvtoolsPath(script);
        c->expect(prefs->uvtoolsFound() == QFileInfo(script).absoluteFilePath(),
                  QStringLiteral("configured UVtools found: %1").arg(prefs->uvtoolsFound()));
        later(10);
    });
    auto uvFile = std::make_shared<QString>();
    // A new result: written to the cache folder, then UVtools is started with it.
    steps->push_back([=] {
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = QObject::connect(slicing, &SliceController::uvtoolsStarted, window,
                                 [=](const QString&, const QString& file) {
                                     QObject::disconnect(*conn);
                                     *uvFile = file;
                                     later(10);
                                 });
        slicing->openInUvtools();
        c->expect(slicing->exporting(), QStringLiteral("Open in UVtools writes a new result"));
    });
    steps->push_back([=] {
        c->expect(QFileInfo(*uvFile).absolutePath() == QFileInfo(*uvDir + QStringLiteral("/cache")).absoluteFilePath() &&
                      uvFile->endsWith(QStringLiteral(".pwma")) && QFileInfo::exists(*uvFile),
                  QStringLiteral("file written to the cache folder: %1").arg(*uvFile));
        c->expect(!slicing->uvtoolsMissing() && slicing->exportMessage().startsWith(QStringLiteral("Opened ")),
                  QStringLiteral("opened message: %1").arg(slicing->exportMessage()));
        // The detached script writes its argument; wait for it.
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            QFile log(*uvDir + QStringLiteral("/args.log"));
            if (log.open(QIODevice::ReadOnly) && QString::fromUtf8(log.readAll()).contains(*uvFile)) {
                later(10);
                return;
            }
            if (timer->elapsed() > waitMs(5000)) {
                c->expect(false, QStringLiteral("UVtools received the file as its argument"));
                later(10);
                return;
            }
            QTimer::singleShot(50, window, [poll] { (*poll)(); });
        };
        (*poll)();
    });
    // The same result again: the file is reused, nothing is written.
    steps->push_back([=] {
        QString started;
        auto conn = QObject::connect(slicing, &SliceController::uvtoolsStarted, window,
                                     [&started](const QString&, const QString& file) { started = file; });
        slicing->openInUvtools();
        QObject::disconnect(conn);
        c->expect(started == *uvFile && !slicing->exporting(),
                  QStringLiteral("current file reused without writing: %1").arg(started));
        // Cache limit: 11 old files, then a resin edit (same layers, other file contents) writes a new one.
        const QDateTime old = QDateTime::currentDateTime().addDays(-1);
        for (int i = 0; i < 11; ++i) {
            QFile d(*uvDir + QStringLiteral("/cache/old-%1.pwma").arg(i));
            if (d.open(QIODevice::WriteOnly)) {
                d.write("x");
                d.close();
            }
            if (d.open(QIODevice::ReadWrite)) { // after closing: closing a written file updates its time
                d.setFileTime(old.addSecs(i), QFileDevice::FileModificationTime);
                d.close();
            }
        }
        resins->setField(QStringLiteral("normalExposureS"), resins->effective().normalExposureS + 0.5);
        auto conn2 = std::make_shared<QMetaObject::Connection>();
        *conn2 = QObject::connect(slicing, &SliceController::uvtoolsStarted, window,
                                  [=](const QString&, const QString& file) {
                                      QObject::disconnect(*conn2);
                                      const QStringList left =
                                          QDir(*uvDir + QStringLiteral("/cache")).entryList(QDir::Files);
                                      c->expect(file != *uvFile && left.size() == SliceController::kUvtoolsCacheFiles &&
                                                    left.contains(QFileInfo(file).fileName()) &&
                                                    left.contains(QFileInfo(*uvFile).fileName()) &&
                                                    !left.contains(QStringLiteral("old-0.pwma")),
                                                QStringLiteral("cache keeps the newest %1: %2")
                                                    .arg(SliceController::kUvtoolsCacheFiles)
                                                    .arg(left.join(QLatin1Char(' '))));
                                      resins->resetField(QStringLiteral("normalExposureS"));
                                      Preferences::instance()->setUvtoolsPath({});
                                      Preferences::instance()->apply();
                                      slicing->setUvtoolsCacheDir({});
                                      later(10);
                                  });
        slicing->openInUvtools();
        c->expect(slicing->exporting(), QStringLiteral("a resin edit writes a new file"));
    });
#endif
    steps->push_back([=] {
        transform->setPosition(0, 5.0);
        c->expect(slicing->outdated(), QStringLiteral("moving the model makes the result outdated"));
        c->expect(!slicing->exportBlocker().isEmpty(), QStringLiteral("export blocked while outdated"));
        // Cancel: a slow slice (fine layers) stops quickly; the previous result stays.
        resins->setField(QStringLiteral("layerHeightMm"), 0.01);
        resins->setField(QStringLiteral("antiAliasing"), 8);
        const int before = slicing->layerCount();
        slicing->slice();
        QTimer::singleShot(30, window, [=] {
            QElapsedTimer t;
            t.start();
            slicing->cancel();
            c->expect(!slicing->busy(), QStringLiteral("cancel returns immediately"));
            c->expect(slicing->layerCount() == before, QStringLiteral("no partial result after cancel"));
            qInfo("self-test-slice: cancel took %lld ms", t.elapsed());
            resins->reset();
            later(300);
        });
    });
    // Empty plate refused.
    steps->push_back([=] {
        scene->clear();
        slicing->slice();
        c->expect(!slicing->busy() && !slicing->message().isEmpty(),
                  QStringLiteral("empty plate refused with a message"));
        scene->undo();
        later(100);
    });
    auto start = std::make_shared<std::function<void()>>();
    *start = [=] {
        if (scene->count() == 0) {
            QTimer::singleShot(100, window, [start] { (*start)(); });
            return;
        }
        later(300);
    };
    QTimer::singleShot(200, window, [start] { (*start)(); });
}

// ---------------------------------------------------------------------------------------------
// Project files

#include "projectcontroller.h"

namespace {
struct Sequence
{
    std::shared_ptr<Checker> c = std::make_shared<Checker>();
    std::shared_ptr<std::vector<std::function<void()>>> steps =
        std::make_shared<std::vector<std::function<void()>>>();
    std::shared_ptr<std::function<void()>> next = std::make_shared<std::function<void()>>();
};
} // namespace

void runProjectSelfTest(QQuickWindow* window, SceneController* scene, ResinController* resins,
                        ProjectController* project, const QString& screenshot)
{
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    const QString dir = QFileInfo(screenshot).absolutePath();
    const QString projDir = dir + QStringLiteral("/proj");
    QDir().mkpath(projDir);
    const QString projectA = projDir + QStringLiteral("/a.rtproj");
    const QString projectB = projDir + QStringLiteral("/b.rtproj");
    const QString bundle = dir + QStringLiteral("/bundle.rtproj");
    auto modelPath = std::make_shared<QString>();
    auto finish = [=](bool crash) {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-project: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-project:   %s", qPrintable(f));
        }
        if (crash && ok) {
            fflush(stdout);
            fflush(stderr);
            std::_Exit(EXIT_SUCCESS); // simulated crash: no cleanup, the recovery copy stays
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish(false);
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    // Runs `start`, then continues once `signal` fired (or fails after a timeout).
    auto await = [=](auto signal, std::function<void()> start, std::function<void(bool)> check) {
        auto conn = std::make_shared<QMetaObject::Connection>();
        auto done = std::make_shared<bool>(false);
        *conn = QObject::connect(project, signal, window, [=](bool ok) {
            QObject::disconnect(*conn);
            *done = true;
            check(ok);
            later(50);
        });
        QTimer::singleShot(30000, window, [=] {
            if (!*done) {
                QObject::disconnect(*conn);
                c->expect(false, QStringLiteral("project operation finished within 30 s"));
                finish(false);
            }
        });
        start();
    };
    auto placementOf = [=](int i) { return scene->scene().objects()[static_cast<std::size_t>(i)].placement; };

    // 1. Wait for the model, change it and the resin, save.
    steps->push_back([=] {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (scene->scene().objects().size() == 1 && !project->busy()) {
                *modelPath = QString::fromStdString(scene->scene().objects()[0].source->path);
                (*next)();
            } else if (timer->elapsed() > waitMs(20000)) {
                c->expect(false, QStringLiteral("model loaded"));
                finish(false);
            } else {
                QTimer::singleShot(50, window, *poll);
            }
        };
        (*poll)();
    });
    steps->push_back([=] {
        const auto& o = scene->scene().objects()[0];
        c->expect(o.source && !o.source->sha256.empty() && o.source->size > 0,
                  QStringLiteral("model source hashed"));
        c->expect(project->modified(), QStringLiteral("a loaded model makes the untitled project modified"));
        resintinker::core::Placement p = o.placement;
        p.position = {12.5, -7.0};
        p.rotationDeg = {0, 0, 30};
        scene->setPlacement(o.id, p, {});
        c->expect(resins->setField(QStringLiteral("normalExposureS"), 3.3), QStringLiteral("resin edit"));
        c->expect(!project->save(), QStringLiteral("save without a file asks for one"));
        await(
            &ProjectController::saved, [=] { project->saveAs(QUrl::fromLocalFile(projectA)); },
            [=](bool ok) {
                c->expect(ok, QStringLiteral("saved a.rtproj: %1").arg(project->message()));
                c->expect(!project->modified(), QStringLiteral("not modified after saving"));
                c->expect(project->filePath() == projectA, QStringLiteral("file path set"));
                c->expect(
                    QFileInfo(projectA).size() < 100000, // JSON + the Home preview; the 2.5 MB mesh is not inside
                    QStringLiteral("linked project is small (%1 bytes)").arg(QFileInfo(projectA).size()));
                c->expect(project->recentProjects().value(0) == projectA, QStringLiteral("recent projects"));
            });
    });
    // 2. Modified marker and undo back to the saved state.
    steps->push_back([=] {
        const auto& o = scene->scene().objects()[0];
        resintinker::core::Placement p = o.placement;
        p.position.x += 10;
        scene->setPlacement(o.id, p, {});
        c->expect(project->modified(), QStringLiteral("moving makes the project modified"));
        scene->undo();
        c->expect(!project->modified(), QStringLiteral("undo back to the saved state clears the marker"));
        later(10);
    });
    // 3. Bundle.
    steps->push_back([=] {
        await(
            &ProjectController::saved, [=] { project->saveBundle(QUrl::fromLocalFile(bundle)); },
            [=](bool ok) {
                c->expect(ok, QStringLiteral("bundle saved: %1").arg(project->message()));
                c->expect(QFileInfo(bundle).size() > 100000,
                          QStringLiteral("bundle holds the model (%1 bytes)").arg(QFileInfo(bundle).size()));
                c->expect(project->filePath() == projectA, QStringLiteral("bundle keeps the project's file"));
            });
    });
    // 4. Reopen: placement and resin edits restored.
    steps->push_back([=] {
        resins->reset();
        scene->clear();
        c->expect(project->modified(), QStringLiteral("clearing makes it modified"));
        await(
            &ProjectController::opened, [=] { project->open(QUrl::fromLocalFile(projectA)); },
            [=](bool ok) {
                c->expect(ok, QStringLiteral("reopened a.rtproj: %1").arg(project->message()));
                c->expect(scene->scene().objects().size() == 1, QStringLiteral("one model after reopening"));
                if (!scene->scene().objects().empty()) {
                    c->near(placementOf(0).position.x, 12.5, QStringLiteral("x restored"));
                    c->near(placementOf(0).rotationDeg.z, 30, QStringLiteral("rotation restored"));
                }
                c->near(resins->effective().normalExposureS, 3.3, QStringLiteral("resin edit restored"));
                c->expect(resins->modified(), QStringLiteral("resin edit restored as an unsaved edit"));
                c->expect(project->profileWarnings().isEmpty(), QStringLiteral("no profile warning"));
                c->expect(!project->modified(), QStringLiteral("not modified after opening"));
            });
    });
    // 5. Missing linked file: placeholder; the bundle still opens.
    steps->push_back([=] {
        c->expect(QFile::rename(*modelPath, *modelPath + QStringLiteral(".away")),
                  QStringLiteral("model moved away"));
        await(
            &ProjectController::opened, [=] { project->open(QUrl::fromLocalFile(projectA)); },
            [=](bool ok) {
                c->expect(ok, QStringLiteral("project opens with a missing model"));
                c->expect(scene->scene().objects().empty() && scene->missing().size() == 1,
                          QStringLiteral("missing model kept as a placeholder"));
                c->expect(scene->count() == 1 && scene->isMissingRow(0),
                          QStringLiteral("listed in the model list"));
                c->expect(project->message().contains(QStringLiteral("Not found")),
                          QStringLiteral("missing model reported: %1").arg(project->message()));
            });
    });
    steps->push_back([=] {
        await(
            &ProjectController::opened, [=] { project->open(QUrl::fromLocalFile(bundle)); },
            [=](bool ok) {
                c->expect(ok && scene->scene().objects().size() == 1 && scene->missing().empty(),
                          QStringLiteral("bundle opens without the STL file"));
                if (!scene->scene().objects().empty()) {
                    c->expect(scene->scene().objects()[0].source->embedded(),
                              QStringLiteral("bundle model embedded"));
                }
            });
    });
    // 6. Locate the missing file, then a changed file.
    steps->push_back([=] {
        await(
            &ProjectController::opened, [=] { project->open(QUrl::fromLocalFile(projectA)); },
            [=](bool) {
                project->locate(0, QUrl::fromLocalFile(*modelPath + QStringLiteral(".away")));
                c->expect(scene->scene().objects().size() == 1 && scene->missing().empty(),
                          QStringLiteral("located model loaded"));
                if (!scene->scene().objects().empty()) {
                    c->near(placementOf(0).position.x, 12.5,
                            QStringLiteral("located model keeps its placement"));
                }
                QFile::rename(*modelPath + QStringLiteral(".away"), *modelPath);
                QFile f(*modelPath);
                if (f.open(QIODevice::ReadWrite)) {
                    f.seek(10); // header bytes: still a valid STL, different checksum
                    f.write("changed!");
                }
            });
    });
    steps->push_back([=] {
        await(
            &ProjectController::opened, [=] { project->open(QUrl::fromLocalFile(projectA)); },
            [=](bool ok) {
                c->expect(ok && scene->scene().objects().size() == 1, QStringLiteral("changed model loads"));
                if (!scene->scene().objects().empty()) {
                    c->expect(scene->isChanged(scene->scene().objects()[0].source.get()),
                              QStringLiteral("changed model flagged"));
                    c->near(placementOf(0).position.x, 12.5,
                            QStringLiteral("changed model keeps its placement"));
                }
                c->expect(project->message().contains(QStringLiteral("Changed")),
                          QStringLiteral("changed model reported: %1").arg(project->message()));
            });
    });
    // 7. Resin checksum warning.
    steps->push_back([=] {
        project->clearMessage();
        const QVariantMap r = resins->saveAs(QStringLiteral("Project test resin"));
        c->expect(r.value(QStringLiteral("ok")).toBool() ||
                      r.value(QStringLiteral("error")).toString().isEmpty(),
                  QStringLiteral("resin saved as a user profile"));
        resins->setField(QStringLiteral("bottomExposureS"), 33.0);
        await(
            &ProjectController::saved, [=] { project->saveAs(QUrl::fromLocalFile(projectB)); },
            [=](bool ok) { c->expect(ok, QStringLiteral("saved b.rtproj")); });
    });
    steps->push_back([=] {
        resins->setField(QStringLiteral("bottomExposureS"), 44.0);
        resins->save(); // the profile itself changes after the project was saved
        c->near(resins->stored().bottomExposureS, 44, QStringLiteral("profile saved with 44 s"));
        await(
            &ProjectController::opened, [=] { project->open(QUrl::fromLocalFile(projectB)); },
            [=](bool ok) {
                c->expect(ok, QStringLiteral("reopened b.rtproj"));
                const QVariantList w = project->profileWarnings();
                c->expect(w.size() == 1, QStringLiteral("one profile warning (got %1)").arg(w.size()));
                if (w.size() == 1) {
                    const QVariantMap m = w[0].toMap();
                    const QVariantList diffs = m.value(QStringLiteral("diffs")).toList();
                    c->expect(m.value(QStringLiteral("kind")).toString() == QLatin1String("resin") &&
                                  diffs.size() == 1 &&
                                  diffs[0].toMap().value(QStringLiteral("field")).toString() ==
                                      QLatin1String("bottomExposureS"),
                              QStringLiteral("warning lists the bottom exposure"));
                }
                c->near(resins->effective().bottomExposureS, 44,
                        QStringLiteral("local profile kept until the choice"));
                project->useProjectProfiles();
                c->near(resins->effective().bottomExposureS, 33, QStringLiteral("project value used"));
                c->expect(project->profileWarnings().isEmpty(), QStringLiteral("warning cleared"));
                c->expect(!project->modified(), QStringLiteral("project values are not a change"));
            });
    });
    // 8. Recovery copy, then a simulated crash.
    steps->push_back([=] {
        const auto& o = scene->scene().objects()[0];
        resintinker::core::Placement p = o.placement;
        p.position = {-20, 15};
        scene->setPlacement(o.id, p, {});
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = QObject::connect(project, &ProjectController::recoveryWritten, window, [=](bool ok) {
            QObject::disconnect(*conn);
            c->expect(ok && QFileInfo::exists(project->recoveryFile()),
                      QStringLiteral("recovery copy written"));
            finish(true);
        });
        project->writeRecoveryNow();
        QTimer::singleShot(20000, window, [=] {
            c->expect(false, QStringLiteral("recovery copy within 20 s"));
            finish(false);
        });
    });
    (*next)();
}

void runRecoverySelfTest(QQuickWindow* window, SceneController* scene, ProjectController* project,
                         const QString& screenshot)
{
    auto c = std::make_shared<Checker>();
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-recovery: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-recovery:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    QTimer::singleShot(300, window, [=] {
        c->expect(project->recoveryAvailable(), QStringLiteral("restore offered after the crash"));
        const QImage offer = window->grabWindow();
        Q_UNUSED(offer);
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = QObject::connect(project, &ProjectController::opened, window, [=](bool ok) {
            QObject::disconnect(*conn);
            c->expect(ok && scene->scene().objects().size() == 1, QStringLiteral("recovery restored"));
            if (!scene->scene().objects().empty()) {
                c->near(scene->scene().objects()[0].placement.position.x, -20,
                        QStringLiteral("unsaved move restored"));
            }
            c->expect(project->modified(), QStringLiteral("restored work is unsaved"));
            c->expect(project->filePath().endsWith(QStringLiteral("b.rtproj")),
                      QStringLiteral("Save points at the original project (%1)").arg(project->filePath()));
            c->expect(!project->recoveryAvailable(), QStringLiteral("offer gone"));
            QTimer::singleShot(200, window, finish);
        });
        project->restoreRecovery();
        QTimer::singleShot(20000, window, [=] {
            c->expect(false, QStringLiteral("restore within 20 s"));
            finish();
        });
    });
}

// ---------------------------------------------------------------------------------------------
// Supports

#include "supportcontroller.h"


void runSupportSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                        SupportController* supports, ResinController* resins, SliceController* slicing,
                        ProjectController* project, const QString& screenshot)
{
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    const QString projectPath = QFileInfo(screenshot).absolutePath() + QStringLiteral("/supports.rtproj");
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-supports: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-supports:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(30, window, *poll);
            }
        };
        (*poll)();
    };
    // World ray from below the model through plate point (x, y) relative to the model's footprint center.
    auto center = std::make_shared<resintinker::core::Vec3d>();
    auto clickUp = [=](double dx, double dy, bool ctrl = false) {
        const auto t0 = std::chrono::steady_clock::now();
        supports->click({center->x + dx, center->y + dy, -50}, {0, 0, 1}, ctrl);
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    auto added = std::make_shared<int>(0);
    auto refused = std::make_shared<int>(0);
    QObject::connect(supports, &SupportController::supportAdded, window,
                     [=](bool ok) { ++(ok ? *added : *refused); });

    steps->push_back([=] {
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model loaded"));
    });
    steps->push_back([=] {
        window->setProperty("mode", QStringLiteral("supports"));
        c->expect(supports->active(), QStringLiteral("Supports mode active"));
        auto* panel = window->findChild<QQuickItem*>(QStringLiteral("supportPanel"));
        c->expect(panel && panel->isVisible(), QStringLiteral("Supports panel shown"));
        waitFor(
            [=] {
                return !supports->preparing() && !supports->displayItems().empty() ? true
                                                                                   : !supports->preparing();
            },
            20000, QStringLiteral("BVH prepared"));
    });
    // A real click on the model goes to the support tools, not to model selection.
    steps->push_back([=] {
        scene->clearSelection();
        const QPointF p(viewport->width() / 2, viewport->height() / 2);
        const QPointF g = viewport->mapToScene(p);
        QMouseEvent press(QEvent::MouseButtonPress, p, g, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, p, g, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(viewport, &press);
        QCoreApplication::sendEvent(viewport, &release);
        later(300);
    });
    steps->push_back([=] {
        c->expect(*added + *refused == 1,
                  QStringLiteral("viewport click reached the support tool (%1)").arg(*added + *refused));
        c->expect(scene->selectionCount() == 0, QStringLiteral("no model selected by the click"));
        // Start from a clean model: undo the support the real click may have placed.
        if (*added == 1) {
            scene->undo();
        }
        const auto b = scene->boundsOf({});
        *center = b.center();
        // Columns from below; the first one lifts the model.
        double worst = 0;
        for (const auto& d : {std::pair{0.4, 0.3}, std::pair{6.0, 3.0}, std::pair{-5.0, -4.0}}) {
            worst = std::max(worst, clickUp(d.first, d.second));
        }
        c->expect(supports->supportCount() == 3,
                  QStringLiteral("3 columns placed (%1)").arg(supports->supportCount()));
        const auto& o = scene->scene().objects()[0];
        c->expect(!o.placement.keepOnPlate &&
                      std::abs(o.placement.elevation - scene->scene().plate().modelElevation()) < 1e-9,
                  QStringLiteral("first support lifted the model"));
        c->timing(worst < 16, QStringLiteral("placing a support took %1 ms").arg(worst));
        qInfo("self-test-supports: slowest placement %.2f ms", worst);
        later(50);
    });
    // Clicking along an existing stem selects it; with "model only" a new support goes through it.
    steps->push_back([=] {
        clickUp(0.4, 0.3);
        c->expect(supports->supportCount() == 3 && supports->selectedCount() == 1,
                  QStringLiteral("click on a support selects it (count %1, selected %2)")
                      .arg(supports->supportCount())
                      .arg(supports->selectedCount()));
        supports->setModelOnly(true);
        clickUp(0.6, 0.3);
        c->expect(supports->supportCount() == 4, QStringLiteral("model only: placed through the support"));
        supports->setModelOnly(false);
        supports->clearSelection();
        // Bridge between two points.
        supports->setKind(QStringLiteral("bridge"));
        clickUp(-3.0, 6.0);
        c->expect(supports->bridgePending(), QStringLiteral("first bridge point pending"));
        clickUp(3.0, 6.0);
        c->expect(!supports->bridgePending() && supports->supportCount() == 5,
                  QStringLiteral("bridge placed (%1)").arg(supports->supportCount()));
        supports->setKind(QStringLiteral("column"));
        c->expect(supports->selectedCount() == 1, QStringLiteral("the placed bridge is selected (active)"));
        supports->clearSelection();
        // Ctrl+click selection, Delete and undo.
        clickUp(6.0, 3.0, true);
        clickUp(-5.0, -4.0, true);
        c->expect(supports->selectedCount() == 2, QStringLiteral("Ctrl+click selected two supports"));
        // X (Blender-style) through the real shortcut path (shortcuts need the active window).
        activateAndWait(window);
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, QStringLiteral("x"));
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyRelease, Qt::Key_X, Qt::NoModifier, QStringLiteral("x"));
        c->expect(supports->supportCount() == 3 && supports->selectedCount() == 0,
                  QStringLiteral("X removed the two selected (%1 left)").arg(supports->supportCount()));
        scene->undo();
        c->expect(supports->supportCount() == 5, QStringLiteral("undo brought them back"));
        // Edit tool: a click on the model does not place.
        supports->setTool(QStringLiteral("edit"));
        clickUp(9.0, -2.0);
        c->expect(supports->supportCount() == 5, QStringLiteral("Edit tool does not place"));
        supports->setTool(QStringLiteral("place"));
        later(50);
    });
    // Tilt marks the model; Z rotation does not.
    steps->push_back([=] {
        const auto& o = scene->scene().objects()[0];
        resintinker::core::Placement p = o.placement;
        p.rotationDeg.z += 90;
        scene->setPlacement(o.id, p, {});
        c->expect(supports->changedModels() == 0, QStringLiteral("Z rotation keeps the supports valid"));
        p.rotationDeg.x += 20;
        scene->setPlacement(o.id, p, {});
        c->expect(supports->changedModels() == 1, QStringLiteral("tilt marks the model"));
        scene->undo();
        scene->undo();
        c->expect(supports->changedModels() == 0, QStringLiteral("undo clears the mark"));
#if !defined(NDEBUG) || defined(RESINTINKER_SANITIZERS_BUILD)
        // Debug/sanitizer builds are ~20× slower: coarser layers keep the test short (same code paths).
        resins->setField(QStringLiteral("layerHeightMm"), 0.2);
        resins->setField(QStringLiteral("antiAliasing"), 2);
#else
        (void)resins;
#endif
        slicing->slice();
        waitFor([=] { return !slicing->busy(); }, 80000, QStringLiteral("slicing finished"));
    });
    steps->push_back([=] {
        c->expect(slicing->hasResult(), QStringLiteral("slice result"));
        const double h = slicing->result() ? slicing->result()->layerHeightMm : 0.05;
        const auto area = [&](double z) {
            return slicing->layerInfo(int(z / h)).value(QStringLiteral("areaMm2")).toDouble();
        };
        const double raft = area(0.5);
        const double stems = area(scene->scene().plate().raftTop() + 3.0);
        qInfo("self-test-supports: raft layer %.1f mm², stem layer %.2f mm², %d layers", raft, stems,
              slicing->layerCount());
        c->expect(raft > 100, QStringLiteral("raft in the first layers (%1 mm²)").arg(raft));
        c->expect(stems > 0.5 && stems < 30, QStringLiteral("stems above the raft (%1 mm²)").arg(stems));
        const auto& o = scene->scene().objects()[0];
        resintinker::core::Placement p = o.placement;
        p.position.x += 1;
        scene->setPlacement(o.id, p, {});
        scene->undo();
        c->expect(!slicing->outdated(), QStringLiteral("undo back: result current"));
        supports->setPlateValue(QStringLiteral("lift"), 7);
        c->expect(slicing->outdated(), QStringLiteral("lift change outdates the slice"));
        const auto meshTris = [=] {
            std::size_t n = 0;
            for (const auto& m : supports->sliceMeshes()) {
                n += m->triangleCount();
            }
            return n;
        };
        const std::size_t mergedTris = meshTris();
        supports->setRaftMerged(false);
        const std::size_t padTris = meshTris();
        c->expect(!supports->raftMerged() && padTris != mergedTris,
                  QStringLiteral("separate raft pads (%1 vs %2 triangles)").arg(padTris).arg(mergedTris));
        c->expect(
            std::abs(scene->scene().objects()[0].placement.elevation - 8.0) < 1e-9,
            QStringLiteral("lift re-applied (%1)").arg(scene->scene().objects()[0].placement.elevation));
        // Project round trip.
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = QObject::connect(project, &ProjectController::saved, window, [=](bool ok) {
            QObject::disconnect(*conn);
            c->expect(ok, QStringLiteral("project saved"));
            later(50);
        });
        project->saveAs(QUrl::fromLocalFile(projectPath));
    });
    steps->push_back([=] {
        const auto before = *scene->scene().objects()[0].supports;
        scene->clear();
        c->expect(supports->supportCount() == 0, QStringLiteral("cleared"));
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = QObject::connect(project, &ProjectController::opened, window, [=](bool ok) {
            QObject::disconnect(*conn);
            c->expect(ok && scene->scene().objects().size() == 1, QStringLiteral("project reopened"));
            if (!scene->scene().objects().empty() && scene->scene().objects()[0].supports) {
                c->expect(*scene->scene().objects()[0].supports == before,
                          QStringLiteral("supports restored"));
            } else {
                c->expect(false, QStringLiteral("supports restored"));
            }
            c->expect(std::abs(scene->scene().plate().lift - 7) < 1e-9, QStringLiteral("lift restored"));
            later(400);
        });
        project->open(QUrl::fromLocalFile(projectPath));
    });
    // Cross bracing, signed raft chamfer, collapsible profile sections.
    steps->push_back([=] {
        const auto meshes = [=] {
            std::size_t tris = 0;
            resintinker::core::Aabb box;
            for (const auto& m : supports->sliceMeshes()) {
                tris += m->triangleCount();
                if (m->bounds().valid) {
                    box.extend(m->bounds().min);
                    box.extend(m->bounds().max);
                }
            }
            return std::pair{tris, box};
        };
        supports->setRaftMerged(true);
        supports->setPlateValue(QStringLiteral("lift"), 3);
        const std::size_t shortTris = meshes().first;
        supports->setPlateValue(QStringLiteral("lift"), 30);
        const std::size_t longTris = meshes().first;
        // Lift moves the model only: trunks get longer, the support triangles stay the same apart from braces
        // (8-sided cylinders, 32 triangles each).
        c->expect(longTris > shortTris && (longTris - shortTris) % 32 == 0,
                  QStringLiteral("braces on long trunks (%1 -> %2 triangles)").arg(shortTris).arg(longTris));
        qInfo("self-test-supports: %zu brace diagonals at lift 30", (longTris - shortTris) / 32);
        // Deleting the supports takes their braces with them; undo brings them back.
        const auto& o = scene->scene().objects()[0];
        std::vector<std::pair<resintinker::core::ObjectId, resintinker::core::SupportId>> rest;
        for (std::size_t k = 1; k < o.supports->supports.size(); ++k) {
            rest.push_back({o.id, o.supports->supports[k].id});
        }
        scene->scene().removeSupports(rest);
        scene->supportsEdited();
        c->expect(meshes().first < shortTris, QStringLiteral("one support: no braces"));
        scene->undo();
        c->expect(meshes().first == longTris, QStringLiteral("undo brings the braces back"));

        const double wide = meshes().second.max.x - meshes().second.min.x;
        supports->setPlateValue(QStringLiteral("raftChamfer"), -0.5);
        c->expect(std::abs(scene->scene().plate().raftChamfer + 0.5) < 1e-9, QStringLiteral("negative chamfer kept"));
        const double narrow = meshes().second.max.x - meshes().second.min.x;
        // The widest part was the bottom (top + 1 mm per side); now it is the top.
        c->expect(std::abs(wide - narrow - 2.0) < 0.1,
                  QStringLiteral("undercut raft (%1 -> %2 mm wide)").arg(wide).arg(narrow));

        auto* prefs = Preferences::instance();
        auto* tip = findItem(window->contentItem(), QStringLiteral("supportSection_tip"));
        c->expect(tip && tip->property("expanded").toBool(), QStringLiteral("Tip section expanded"));
        if (tip) {
            tip->setProperty("expanded", false);
        }
        c->expect(prefs && prefs->supportSectionCollapsed(QStringLiteral("tip")),
                  QStringLiteral("collapsed Tip section remembered"));
        for (const char* id : {"stem", "base", "bracing", "raft"}) {
            c->expect(findItem(window->contentItem(), QStringLiteral("supportSection_") + QLatin1String(id)) !=
                          nullptr,
                      QStringLiteral("section %1").arg(QLatin1String(id)));
        }
        if (tip) {
            tip->setProperty("expanded", true);
        }
        later(200);
    });
    (*next)();
}

// ---------------------------------------------------------------------------------------------
// View block

#include "preferences.h"

void runViewSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                     SupportController* supports, ResinController* resins, SliceController* slicing,
                     const QString& screenshot)
{
    using resintinker::core::ViewCategory;
    using resintinker::core::Visibility;
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    Preferences* prefs = Preferences::instance();
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-view: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-view:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(30, window, *poll);
            }
        };
        (*poll)();
    };
    auto center = std::make_shared<resintinker::core::Vec3d>();
    auto clickUp = [=](double dx, double dy) {
        supports->click({center->x + dx, center->y + dy, -50}, {0, 0, 1}, false);
    };
    // Color of the viewport pixel at a world point (rendered frame).
    auto pixelAt = [=](QPointF viewportPos) {
        const QImage img = window->grabWindow();
        const QPointF p = viewport->mapToScene(viewportPos) * window->devicePixelRatio();
        return img.pixelColor(p.toPoint());
    };
    // Repeater delegates are not QObject children of the window's content: walk the visual item tree.
    auto findItem = std::make_shared<std::function<QQuickItem*(QQuickItem*, const QString&)>>();
    *findItem = [findItem](QQuickItem* item, const QString& name) -> QQuickItem* {
        if (item->objectName() == name) {
            return item;
        }
        for (QQuickItem* child : item->childItems()) {
            if (QQuickItem* found = (*findItem)(child, name)) {
                return found;
            }
        }
        return nullptr;
    };
    auto pressButton = [=](const QString& name) {
        QObject* b = (*findItem)(window->contentItem(), name);
        c->expect(b != nullptr, QStringLiteral("button %1 exists").arg(name));
        if (b) {
            QMetaObject::invokeMethod(b, "clicked");
        }
    };
    auto uploads = std::make_shared<quint64>(0);
    auto colors = std::make_shared<std::vector<QColor>>();
    const QPointF mid(viewport->width() / 2, viewport->height() / 2);

    steps->push_back([=] {
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model loaded"));
    });
    steps->push_back([=] {
        c->expect(prefs && prefs->view() == resintinker::core::ViewSettings{},
                  QStringLiteral("defaults at start"));
        auto* block = window->findChild<QQuickItem*>(QStringLiteral("viewBlock"));
        c->expect(block && block->isVisible(), QStringLiteral("View block shown"));
        c->expect(window->findChild<QQuickItem*>(QStringLiteral("plateRow")) != nullptr,
                  QStringLiteral("Plates block with the plate row"));
        window->setProperty("mode", QStringLiteral("supports"));
        waitFor([=] { return !supports->preparing(); }, 20000, QStringLiteral("BVH prepared"));
    });
    steps->push_back([=] {
        *center = scene->boundsOf({}).center();
        for (const auto& d : {std::pair{0.4, 0.3}, std::pair{6.0, 3.0}, std::pair{-5.0, -4.0}}) {
            clickUp(d.first, d.second);
        }
        c->expect(supports->supportCount() == 3, QStringLiteral("3 supports placed"));
        supports->clearSelection();
        later(300);
    });
    // Models: visible / semi-transparent / hidden give three different pixels at the model center;
    // no vertex upload for the changes.
    steps->push_back([=] {
        *uploads = viewport->vertexUploads();
        colors->push_back(pixelAt(mid));
        pressButton(QStringLiteral("view_models_1"));
        c->expect(prefs->view().mode(ViewCategory::Models) == Visibility::Transparent,
                  QStringLiteral("panel button: models semi-transparent"));
        later(150);
    });
    steps->push_back([=] {
        colors->push_back(pixelAt(mid));
        pressButton(QStringLiteral("view_models_2"));
        later(150);
    });
    steps->push_back([=] {
        colors->push_back(pixelAt(mid));
        const auto& v = *colors;
        qInfo("self-test-view: model pixel visible %s, semi %s, hidden %s", qPrintable(v[0].name()),
              qPrintable(v[1].name()), qPrintable(v[2].name()));
        c->expect(v[0] != v[1] && v[1] != v[2] && v[0] != v[2],
                  QStringLiteral("three model states look different"));
        // Hidden models take no clicks: neither supports nor selection.
        clickUp(9.0, -2.0);
        c->expect(supports->supportCount() == 3, QStringLiteral("hidden model: no support placed"));
        window->setProperty("mode", QStringLiteral("transform"));
        scene->clearSelection();
        const QPointF g = viewport->mapToScene(mid);
        QMouseEvent press(QEvent::MouseButtonPress, mid, g, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, mid, g, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(viewport, &press);
        QCoreApplication::sendEvent(viewport, &release);
        later(400);
    });
    steps->push_back([=] {
        c->expect(scene->selectionCount() == 0, QStringLiteral("hidden model: click does not select"));
        prefs->setViewMode(int(ViewCategory::Models), int(Visibility::Visible));
        window->setProperty("mode", QStringLiteral("supports"));
        // Hidden stems and tips: a click along an existing support reaches the model (adds a support, which
        // becomes the only selected one).
        supports->clearSelection();
        prefs->setViewMode(int(ViewCategory::Stems), int(Visibility::Hidden));
        prefs->setViewMode(int(ViewCategory::Tips), int(Visibility::Hidden));
        clickUp(0.4, 0.3);
        c->expect(supports->supportCount() == 4 && supports->selectedCount() == 1,
                  QStringLiteral("click through hidden supports placed one (count %1, selected %2)")
                      .arg(supports->supportCount())
                      .arg(supports->selectedCount()));
        // Only the tips semi-transparent: Place still goes through; Ctrl+click still selects.
        prefs->setViewMode(int(ViewCategory::Stems), int(Visibility::Visible));
        prefs->setViewMode(int(ViewCategory::Tips), int(Visibility::Transparent));
        clickUp(0.5, 0.3);
        c->expect(supports->supportCount() == 5 && supports->selectedCount() == 1,
                  QStringLiteral("click through semi-transparent tips placed one (count %1, selected %2)")
                      .arg(supports->supportCount())
                      .arg(supports->selectedCount()));
        supports->clearSelection();
        supports->click({center->x + 0.4, center->y + 0.3, -50}, {0, 0, 1}, true);
        c->expect(supports->selectedCount() == 1,
                  QStringLiteral("Ctrl+click selects a semi-transparent support"));
        supports->clearSelection();
        prefs->setViewMode(int(ViewCategory::Tips), int(Visibility::Visible));
        clickUp(0.4, 0.3);
        c->expect(supports->selectedCount() == 1,
                  QStringLiteral("visible again: the click selects a support"));
        supports->clearSelection();
#if !defined(NDEBUG) || defined(RESINTINKER_SANITIZERS_BUILD)
        resins->setField(QStringLiteral("layerHeightMm"),
                         0.2); // debug builds: coarse layers (same code paths)
        resins->setField(QStringLiteral("antiAliasing"), 2);
#else
        (void)resins;
#endif
        slicing->slice();
        waitFor([=] { return !slicing->busy(); }, 80000, QStringLiteral("slicing finished"));
    });
    // Display only: view changes do not outdate the slice.
    steps->push_back([=] {
        c->expect(slicing->hasResult() && !slicing->outdated(), QStringLiteral("slice result current"));
        const auto meshes = supports->sliceMeshes().size();
        for (int cat = 0; cat < resintinker::core::kViewCategoryCount; ++cat) {
            prefs->setViewMode(cat, int(Visibility::Hidden));
        }
        prefs->setViewOpacity(0.6);
        c->expect(!slicing->outdated(), QStringLiteral("hiding everything keeps the slice current"));
        c->expect(supports->sliceMeshes().size() == meshes, QStringLiteral("sliced supports unchanged"));
        later(150);
    });
    steps->push_back([=] {
        // The plate hidden: the pixel at the plate center under the model area becomes the background.
        const QColor allHidden = pixelAt(mid);
        prefs->setViewMode(int(ViewCategory::Plate), int(Visibility::Visible));
        const QColor plateOnly = pixelAt(QPointF(viewport->width() * 0.5, viewport->height() * 0.92));
        prefs->setViewMode(int(ViewCategory::Plate), int(Visibility::Hidden));
        const QColor noPlate = pixelAt(QPointF(viewport->width() * 0.5, viewport->height() * 0.92));
        c->expect(plateOnly != noPlate, QStringLiteral("hiding the plate changes the image"));
        (void)allHidden;
        // Persistence: the settings file holds the state.
        prefs->setViewMode(int(ViewCategory::Raft), int(Visibility::Transparent));
        prefs->setViewCollapsed(true);
        prefs->sync();
        const auto stored = resintinker::settings::SettingsStore(prefs->fileName()).loadView();
        c->expect(stored == prefs->view(), QStringLiteral("view settings persisted"));
        c->expect(std::abs(stored.opacity - 0.6) < 1e-9 && stored.viewCollapsed,
                  QStringLiteral("opacity and collapse persisted"));
        c->expect(viewport->vertexUploads() == *uploads,
                  QStringLiteral("no vertex upload for view changes (%1 → %2)")
                      .arg(*uploads)
                      .arg(viewport->vertexUploads()));
        // Final screenshot: semi-transparent model with visible supports.
        auto v = resintinker::core::ViewSettings{};
        v.setMode(ViewCategory::Models, Visibility::Transparent);
        for (int cat = 0; cat < resintinker::core::kViewCategoryCount; ++cat) {
            prefs->setViewMode(cat, int(v.modes[std::size_t(cat)]));
        }
        prefs->setViewOpacity(0.35);
        prefs->setViewCollapsed(false);
        later(300);
    });
    (*next)();
}

#include "islandcontroller.h"

void runSupportEditingSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                               SupportController* supports, ResinController* resins,
                               const QString& screenshot)
{
    namespace core = resintinker::core;
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    IslandController* islands = IslandController::instance();
    Preferences* prefs = Preferences::instance();
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-support-editing: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-support-editing:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(30, window, *poll);
            }
        };
        (*poll)();
    };
    auto center = std::make_shared<core::Vec3d>();
    auto clickUp = [=](double dx, double dy, bool ctrl = false) {
        supports->click({center->x + dx, center->y + dy, -50}, {0, 0, 1}, ctrl);
    };
    auto rayUp = [=](double dx, double dy) {
        return std::pair{core::Vec3d{center->x + dx, center->y + dy, -50}, core::Vec3d{0, 0, 1}};
    };
    // The supports of the model, sorted by id.
    auto supportList = [=] {
        const auto& o = scene->scene().objects()[0];
        return o.supports ? o.supports->supports : std::vector<core::Support>{};
    };
    auto worldTip = [=](const core::SupportTip& tip) {
        const auto w = scene->worldTransform(scene->scene().objects()[0]);
        return w.linear * tip.point + w.translation;
    };
    // Islands near the plate point (dx, dy) of the model center.
    auto islandNear = [=](double dx, double dy, double tol) {
        for (const auto& i : islands->islands()) {
            if (std::hypot(i.center.x - (center->x + dx), i.center.y - (center->y + dy)) < tol) {
                return true;
            }
        }
        return false;
    };
    auto checkStart = std::make_shared<QElapsedTimer>();
    // Activate first (activation can deliver a hover event from the real pointer), then send keys
    // synchronously.
    auto activate = [=] { activateAndWait(window); };
    auto key = [=](Qt::Key k, const QString& text) {
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyPress, k, Qt::NoModifier, text);
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyRelease, k, Qt::NoModifier, text);
    };

    // Red samples in the viewport (island markers, overhang tint).
    auto countRed = [=] {
        const QImage img = window->grabWindow();
        const QRectF r = viewport->mapRectToScene(QRectF(0, 0, viewport->width(), viewport->height()));
        int n = 0;
        for (int y = int(r.top()); y < int(r.bottom()); y += 2) {
            for (int x = int(r.left()); x < int(r.right()); x += 2) {
                const QColor px = img.pixelColor(x, y);
                n += px.red() > 120 && px.red() > px.green() * 1.6 && px.red() > px.blue() * 1.6;
            }
        }
        return n;
    };
    // Fit, then tilt the camera about its own X axis so it looks at the model from below (plate and raft
    // hidden).
    auto viewFromBelow = [=] {
        viewport->fitView();
        QVariantMap st = viewport->cameraState();
        const QVariantList q = st.value(QStringLiteral("orientation")).toList();
        const double a = 0.5 * (130.0 * M_PI / 180.0);
        const double qw = q[0].toDouble(), qx = q[1].toDouble(), qy = q[2].toDouble(), qz = q[3].toDouble();
        const double rw = std::cos(a), rx = std::sin(a);
        st.insert(QStringLiteral("orientation"),
                  QVariantList{qw * rw - qx * rx, qw * rx + qx * rw, qy * rw + qz * rx, qz * rw - qy * rx});
        viewport->setCameraState(st);
        prefs->setViewMode(int(core::ViewCategory::Plate), int(core::Visibility::Hidden));
        prefs->setViewMode(int(core::ViewCategory::Raft), int(core::Visibility::Hidden));
    };
    auto viewNormal = [=] {
        viewport->resetView();
        prefs->setViewMode(int(core::ViewCategory::Plate), int(core::Visibility::Visible));
        prefs->setViewMode(int(core::ViewCategory::Raft), int(core::Visibility::Visible));
    };
    auto counts = std::make_shared<std::array<int, 4>>();

    steps->push_back([=] {
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model loaded"));
    });
    steps->push_back([=] {
#if !defined(NDEBUG) || defined(RESINTINKER_SANITIZERS_BUILD)
        // Debug/sanitizer builds are ~20× slower: coarser layers keep the test short (same code paths).
        resins->setField(QStringLiteral("layerHeightMm"), 0.2);
        resins->setField(QStringLiteral("antiAliasing"), 2);
#else
        (void)resins;
#endif
        c->expect(islands && prefs, QStringLiteral("controllers"));
        c->expect(!islands->enabled(), QStringLiteral("no island check outside the Supports mode"));
        window->setProperty("mode", QStringLiteral("supports"));
        c->expect(supports->active() && islands->enabled(), QStringLiteral("Supports mode: island check on"));
        c->expect(viewport->overhangsShown(), QStringLiteral("overhang tint on in the Supports mode"));
        // Reference point: the lowest vertex of the model (the sphere bottom; the handle shifts the bounds).
        const auto& o = scene->scene().objects()[0];
        const auto w = scene->worldTransform(o);
        const auto& pos = o.mesh->positions();
        core::Vec3d lowest{0, 0, 1e30};
        for (std::size_t k = 0; k + 2 < pos.size(); k += 3) {
            const core::Vec3d p = w.linear * core::Vec3d{pos[k], pos[k + 1], pos[k + 2]} + w.translation;
            if (p.z < lowest.z) {
                lowest = p;
            }
        }
        *center = lowest;
        waitFor([=] { return !supports->preparing(); }, 20000, QStringLiteral("BVH prepared"));
    });
    // A column away from the lowest point: the sphere bottom becomes an island (found automatically).
    steps->push_back([=] {
        clickUp(6.0, 3.0);
        c->expect(supports->supportCount() == 1, QStringLiteral("first column"));
        checkStart->start();
        later(100);
    });
    steps->push_back([=] {
        c->expect(islands->checking() && !islands->checked(), QStringLiteral("check pending after a change"));
        waitFor([=] { return islands->checked() && !islands->checking(); }, 60000,
                QStringLiteral("automatic island check finished"));
    });
    steps->push_back([=] {
        const qint64 ms = checkStart->elapsed();
        c->expect(ms >= IslandController::kDebounceMs - 50,
                  QStringLiteral("check waited for the quiet period (%1 ms)").arg(ms));
        c->expect(
            islandNear(0, 0, 2.5),
            QStringLiteral("island at the unsupported sphere bottom (%1 islands)").arg(islands->count()));
        qInfo("self-test-support-editing: island check in %lld ms (incl. %d ms debounce), %d islands", ms,
              IslandController::kDebounceMs, islands->count());
        for (const auto& i : islands->islands()) {
            qInfo("self-test-support-editing:   island layer %d at (%.2f, %.2f, %.2f) rel. center, %.2f mm²",
                  i.layer, i.center.x - center->x, i.center.y - center->y, i.center.z, i.areaMm2);
        }
        // Jump to the first island.
        islands->focus(0);
        const auto t = viewport->camera().target();
        const auto i0 = islands->islands()[0].center;
        c->expect(std::hypot(t.x - i0.x, t.y - i0.y) < 0.01 && std::abs(t.z - i0.z) < 0.01,
                  QStringLiteral("focus moved the view to the island"));
        // Markers by pixels (overhang tint off): visible from below, hidden by the model from above.
        prefs->setViewOverhangs(false);
        viewFromBelow();
        later(400);
    });
    steps->push_back([=] {
        (*counts)[0] = countRed();
        QString f = screenshot;
        window->grabWindow().save(f.replace(QStringLiteral(".png"), QStringLiteral("-islands.png")));
        viewNormal();
        later(400);
    });
    steps->push_back([=] {
        (*counts)[1] = countRed();
        prefs->setViewIslands(false);
        later(400);
    });
    steps->push_back([=] {
        (*counts)[2] = countRed();
        viewFromBelow();
        later(400);
    });
    steps->push_back([=] {
        (*counts)[3] = countRed();
        const auto& n = *counts;
        c->expect(n[0] > n[3] + 10,
                  QStringLiteral("island marker visible from below (%1 vs %2)").arg(n[0]).arg(n[3]));
        c->expect(
            std::abs(n[1] - n[2]) <= 10,
            QStringLiteral("island marker hidden by the model from above (%1 vs %2)").arg(n[1]).arg(n[2]));
        viewNormal();
        prefs->setViewOverhangs(true);
        prefs->setViewIslands(true);
        waitFor([=] { return islands->checked() && !islands->checking(); }, 60000,
                QStringLiteral("check after Islands back on"));
    });
    steps->push_back([=] {
        // While the result is recomputed the last markers stay (greyed) and follow their model.
        const auto before = islands->markerPositions();
        TransformController* transform = TransformController::instance();
        scene->selectObject(scene->scene().objects().front().id, Qt::NoModifier);
        const double x0 = transform->posX();
        transform->setPosition(0, x0 + 5.0);
        const auto moved = islands->markerPositions();
        c->expect(islands->stale() && viewport->islandMarkersShown() && moved.size() == before.size() &&
                      !moved.empty() && std::abs(moved[0].x - before[0].x - 5.0) < 1e-6 &&
                      std::abs(moved[0].y - before[0].y) < 1e-6,
                  QStringLiteral("stale island markers kept and moved with the model"));
        scene->undo();
        // Support it: the island goes away.
        clickUp(0.3, 0.2);
        c->expect(islands->stale(), QStringLiteral("stale markers while re-checking"));
        waitFor([=] { return islands->checked() && !islands->checking(); }, 60000,
                QStringLiteral("re-check after supporting"));
    });
    steps->push_back([=] {
        c->expect(!islandNear(0, 0, 2.5), QStringLiteral("supported bottom is no longer an island"));
        // Minimum size: raising it re-runs the check and never adds islands.
        const int before = islands->count();
        prefs->setViewIslandMinPixels(100);
        c->expect(islands->checking(), QStringLiteral("min size change schedules a check"));
        waitFor([=] { return islands->checked() && !islands->checking(); }, 60000,
                QStringLiteral("re-check after the min size change"));
        // Store the count for the next step.
        window->setProperty("rfIslandsBefore", before);
    });
    steps->push_back([=] {
        const int before = window->property("rfIslandsBefore").toInt();
        c->expect(islands->count() <= before,
                  QStringLiteral("larger min size: %1 ≤ %2 islands").arg(islands->count()).arg(before));
        prefs->setViewIslandMinPixels(2);
        // Turning Islands off hides the results.
        prefs->setViewIslands(false);
        c->expect(!islands->enabled() && islands->count() == 0 && !viewport->islandMarkersShown(),
                  QStringLiteral("Islands off: no results, no markers"));
        prefs->setViewIslands(true);
        // Overhangs switch.
        prefs->setViewOverhangs(false);
        c->expect(!viewport->overhangsShown(), QStringLiteral("overhang tint off"));
        prefs->setViewOverhangs(true);
        later(50);
    });
    // Apply to selected: profile values onto the selected support, one undo step.
    steps->push_back([=] {
        const auto list = supportList();
        c->expect(list.size() == 2, QStringLiteral("two supports"));
        supports->setTool(QStringLiteral("edit"));
        clickUp(6.0, 3.0);
        c->expect(supports->selectedCount() == 1, QStringLiteral("support selected in Edit"));
        const double oldStem = list[0].params.stemDiameter;
        supports->setField(QStringLiteral("stemDiameter"), 1.4);
        c->expect(supportList()[0].params.stemDiameter == oldStem,
                  QStringLiteral("profile edit does not change the placed support"));
        const int changed = supports->applyToSelected();
        c->expect(changed == 1 && std::abs(supportList()[0].params.stemDiameter - 1.4) < 1e-9 &&
                      std::abs(supportList()[1].params.stemDiameter - oldStem) < 1e-9,
                  QStringLiteral("Apply to selected changed only the selected support"));
        scene->undo();
        c->expect(std::abs(supportList()[0].params.stemDiameter - oldStem) < 1e-9,
                  QStringLiteral("one undo restores it"));
        supports->resetEdits();
        later(50);
    });
    // Tip drag: press on the selected tip (a horizontal ray from the side at the tip height), drag by rays
    // from below, release: one undo step. Then a cancelled drag.
    steps->push_back([=] {
        const core::Support start = supportList()[0];
        const core::Vec3d tip = worldTip(start.a);
        const core::Vec3d origin{tip.x + 40, tip.y, tip.z - 0.6 * start.params.tipLength};
        const bool began = supports->beginTipDrag(origin, {-1, 0, 0});
        c->expect(began, QStringLiteral("press on the selected tip starts a tip drag"));
        if (began) {
            for (int k = 1; k <= 4; ++k) {
                const auto [o, d] = rayUp(6.0 + 0.5 * k, 3.0);
                supports->dragTip(o, d);
            }
            supports->endTipDrag(false);
        }
        const core::Vec3d moved = worldTip(supportList()[0].a);
        c->expect(std::abs(moved.x - (center->x + 8.0)) < 0.05 &&
                      std::abs(moved.y - (center->y + 3.0)) < 0.05,
                  QStringLiteral("tip moved along the surface to (%1, %2)")
                      .arg(moved.x - center->x)
                      .arg(moved.y - center->y));
        scene->undo();
        c->expect(supportList()[0] == start, QStringLiteral("one undo step for the whole drag"));
        // Press on the trunk (low on it) starts a trunk drag (add-tree-supports); cancelled here.
        c->expect(supports->beginTipDrag({tip.x + 40, tip.y, 2.0}, {-1, 0, 0}),
                  QStringLiteral("press on the trunk starts a trunk drag"));
        supports->endTipDrag(true);
        c->expect(supportList()[0] == start, QStringLiteral("cancelled trunk drag changes nothing"));
        // Cancelled drag (Esc): back to the start without a history step.
        if (supports->beginTipDrag(origin, {-1, 0, 0})) {
            const auto [o, d] = rayUp(8.0, 3.0);
            supports->dragTip(o, d);
            supports->cancel();
        }
        c->expect(supportList()[0] == start && !supports->tipDragging(),
                  QStringLiteral("cancelled drag restores the tip"));
        later(50);
    });
    // G: move both supports together; Enter confirms (one undo), Esc cancels. Through the real shortcuts.
    steps->push_back([=] {
        clickUp(0.3, 0.2, true);
        c->expect(supports->selectedCount() == 2, QStringLiteral("two supports selected"));
        const auto before = supportList();
        const core::Vec3d a0 = worldTip(before[0].a), b0 = worldTip(before[1].a);
        auto [o0, d0] = rayUp(1.0, 1.0);
        activate();
        supports->hover(o0, d0);
        key(Qt::Key_G, QStringLiteral("g"));
        c->expect(supports->moving(), QStringLiteral("G starts moving"));
        auto [o1, d1] = rayUp(3.0, 1.0);
        supports->hover(o1, d1);
        key(Qt::Key_Return, QString());
        c->expect(!supports->moving(), QStringLiteral("Enter confirms"));
        const auto after = supportList();
        const core::Vec3d a1 = worldTip(after[0].a), b1 = worldTip(after[1].a);
        c->expect(std::abs(a1.x - a0.x - 2.0) < 0.2 && std::abs(b1.x - b0.x - 2.0) < 0.2 &&
                      std::abs(a1.y - a0.y) < 0.2 && std::abs(b1.y - b0.y) < 0.2,
                  QStringLiteral("both tips moved +2 mm in X (%1, %2)").arg(a1.x - a0.x).arg(b1.x - b0.x));
        scene->undo();
        c->expect(supportList() == before, QStringLiteral("one undo step for the move"));
        activate();
        supports->hover(o0, d0);
        key(Qt::Key_G, QStringLiteral("g"));
        supports->hover(o1, d1);
        key(Qt::Key_Escape, QString());
        c->expect(!supports->moving() && supportList() == before, QStringLiteral("Esc cancels the move"));
        c->expect(supports->selectedCount() == 2, QStringLiteral("Esc during G keeps the selection"));
        later(300);
    });
    steps->push_back([=] {
        const quint64 uploads = viewport->vertexUploads();
        prefs->setViewOverhangAngle(30);
        later(200);
        window->setProperty("rfUploads", QVariant::fromValue(uploads));
    });
    steps->push_back([=] {
        c->expect(viewport->vertexUploads() == window->property("rfUploads").toULongLong(),
                  QStringLiteral("overhang angle change uploads no vertices"));
        prefs->setViewOverhangAngle(45);
        waitFor([=] { return islands->checked() && !islands->checking(); }, 60000,
                QStringLiteral("final island check"));
    });
    // Overhang tint by pixels: view the model from below, compare reddish pixels with the tint on and off.
    auto reddish = std::make_shared<std::array<int, 2>>();
    steps->push_back([=] {
        supports->clearSelection();
        viewFromBelow();
        prefs->setViewOverhangs(true);
        later(400);
    });
    steps->push_back([=] {
        (*reddish)[0] = countRed();
        QString below = screenshot;
        below.replace(QStringLiteral(".png"), QStringLiteral("-overhangs.png"));
        window->grabWindow().save(below);
        prefs->setViewOverhangs(false);
        later(400);
    });
    steps->push_back([=] {
        (*reddish)[1] = countRed();
        c->expect((*reddish)[0] > (*reddish)[1] + 200,
                  QStringLiteral("overhangs tinted when seen from below (%1 vs %2 red samples)")
                      .arg((*reddish)[0])
                      .arg((*reddish)[1]));
        prefs->setViewOverhangs(true);
        viewNormal();
        later(400);
    });
    QTimer::singleShot(0, window, [next] { (*next)(); });
}

// ---- --self-test-tree-supports (openspec add-tree-supports) ----

void runTreeSupportsSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                             SupportController* supports, const QString& screenshot)
{
    namespace core = resintinker::core;
    using Style = SupportController::DisplayItem::Style;
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-tree-supports: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-tree-supports:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(30, window, *poll);
            }
        };
        (*poll)();
    };
    auto center = std::make_shared<core::Vec3d>();
    auto clickUp = [=](double dx, double dy, bool ctrl = false) {
        supports->click({center->x + dx, center->y + dy, -50}, {0, 0, 1}, ctrl);
    };
    auto rayUp = [=](double dx, double dy) {
        return std::pair{core::Vec3d{center->x + dx, center->y + dy, -50}, core::Vec3d{0, 0, 1}};
    };
    auto supportList = [=] {
        const auto& o = scene->scene().objects()[0];
        return o.supports ? o.supports->supports : std::vector<core::Support>{};
    };
    auto findSupport = [=](core::SupportId id) {
        for (const auto& s : supportList()) {
            if (s.id == id) {
                return s;
            }
        }
        return core::Support{};
    };
    auto objId = [=] { return scene->scene().objects()[0].id; };
    // Resolved support (world) as the viewport shows it.
    auto built = [=](core::SupportId id) {
        const auto& o = scene->scene().objects()[0];
        std::vector<core::PlacedObject> all;
        const auto w = scene->worldTransform(o);
        all.push_back({&o, supports->bvhs().get(o.mesh), w.linear, w.translation});
        return core::resolveSupport(findSupport(id), all[0], all, scene->scene().plate());
    };
    auto hasStyle = [=](Style st) {
        for (const auto& it : supports->displayItems()) {
            if (it.style == st) {
                return true;
            }
        }
        return false;
    };
    auto key = [=](Qt::Key k, const QString& text, Qt::KeyboardModifiers mods = Qt::NoModifier) {
        activateAndWait(window);
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyPress, k, mods, text);
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyRelease, k, mods, text);
    };
    auto angleFromVertical = [](core::Vec3d lower, core::Vec3d upper) {
        const core::Vec3d v = upper - lower;
        return std::acos(v.z / core::length(v)) * 180.0 / M_PI;
    };
    auto trunkId = std::make_shared<core::SupportId>(0);
    auto bridgeId = std::make_shared<core::SupportId>(0);

    steps->push_back([=] {
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model loaded"));
    });
    steps->push_back([=] {
        // Mode shortcuts (Ctrl+4, Ctrl+1, Ctrl+2, Ctrl+3).
        key(Qt::Key_4, QStringLiteral("4"), Qt::ControlModifier);
        c->expect(window->property("mode").toString() == QStringLiteral("slice"),
                  QStringLiteral("Ctrl+4: Slice"));
        key(Qt::Key_1, QStringLiteral("1"), Qt::ControlModifier);
        c->expect(window->property("mode").toString() == QStringLiteral("transform"),
                  QStringLiteral("Ctrl+1: Transform"));
        key(Qt::Key_2, QStringLiteral("2"), Qt::ControlModifier);
        c->expect(window->property("mode").toString() == QStringLiteral("hollow"),
                  QStringLiteral("Ctrl+2: Hollow"));
        key(Qt::Key_3, QStringLiteral("3"), Qt::ControlModifier);
        c->expect(supports->active(), QStringLiteral("Ctrl+3: Supports mode"));
        const auto& o = scene->scene().objects()[0];
        const auto w = scene->worldTransform(o);
        const auto& pos = o.mesh->positions();
        core::Vec3d lowest{0, 0, 1e30};
        for (std::size_t k = 0; k + 2 < pos.size(); k += 3) {
            const core::Vec3d p = w.linear * core::Vec3d{pos[k], pos[k + 1], pos[k + 2]} + w.translation;
            if (p.z < lowest.z) {
                lowest = p;
            }
        }
        *center = lowest;
        waitFor([=] { return !supports->preparing() && supports->bvhs().ready(o.mesh.get()); }, 20000,
                QStringLiteral("BVH ready"));
    });
    steps->push_back([=] {
        // Placing selects the new support and makes it active.
        clickUp(0.3, 0.2);
        c->expect(supports->supportCount() == 1 && supports->selectedCount() == 1,
                  QStringLiteral("placed support is selected"));
        *trunkId = supports->activeSupport().second;
        c->expect(*trunkId == supportList()[0].id, QStringLiteral("placed support is active"));
        c->expect(hasStyle(Style::Active), QStringLiteral("active support drawn in the active color"));
        // Default lift (5 mm): a branch 5 mm away cannot reach the short trunk at 45°.
        key(Qt::Key_E, QStringLiteral("e"));
        c->expect(supports->growing(), QStringLiteral("E starts adding branches"));
        clickUp(5.0, 0.2);
        c->expect(findSupport(*trunkId).branches.empty() &&
                      supports->message().contains(QStringLiteral("too far")),
                  QStringLiteral("too far: no branch (%1)").arg(supports->message()));
        key(Qt::Key_Escape, QString());
        c->expect(!supports->growing(), QStringLiteral("Esc stops E"));
        // A higher lift gives the trunk room.
        supports->setPlateValue(QStringLiteral("lift"), 15.0);
        c->expect(std::abs(supports->lift() - 15.0) < 1e-9, QStringLiteral("lift 15 mm"));
        // Three more supports; Ctrl+click order decides the active one.
        supports->clearSelection();
        for (double dx : {-8.0, 8.0}) {
            clickUp(dx, -6.0);
        }
        supports->setKind(QStringLiteral("bridge"));
        clickUp(-4.0, 8.0);
        clickUp(4.0, 8.0);
        supports->setKind(QStringLiteral("column"));
        *bridgeId = supports->activeSupport().second;
        c->expect(findSupport(*bridgeId).kind == core::SupportKind::Bridge,
                  QStringLiteral("bridge placed, active"));
        key(Qt::Key_E, QStringLiteral("e"));
        c->expect(!supports->growing() && supports->message().contains(QStringLiteral("bridge")),
                  QStringLiteral("E on a bridge explains (%1)").arg(supports->message()));
        supports->clearSelection();
        clickUp(-8.0, -6.0, true);
        clickUp(8.0, -6.0, true);
        clickUp(0.3, 0.2, true);
        c->expect(supports->selectedCount() == 3 && supports->activeSupport().second == *trunkId,
                  QStringLiteral("Ctrl+click: three selected, the last one active"));
        c->expect(hasStyle(Style::Selected) && hasStyle(Style::Active),
                  QStringLiteral("selected and active colors differ"));
        // E grows from the active support (the last Ctrl+clicked).
        key(Qt::Key_E, QStringLiteral("e"));
        c->expect(supports->growing(), QStringLiteral("E on the active column"));
        clickUp(5.0, 0.2);
        clickUp(-5.0, 1.0);
        clickUp(0.5, 5.0);
        const auto s = findSupport(*trunkId);
        c->expect(s.branches.size() == 3 && supports->growing(),
                  QStringLiteral("three branches, E still active (%1)").arg(s.branches.size()));
        const auto b = built(*trunkId);
        bool angles = b.problem == core::SupportProblem::None && b.branches.size() == 3;
        for (const auto& br : b.branches) {
            angles = angles && angleFromVertical(br.node, br.end) <= 45.5 && !br.steep &&
                     std::abs(br.node.x - b.trunkTop.x) < 1e-6 && br.node.z <= b.trunkTop.z + 1e-6;
        }
        c->expect(angles, QStringLiteral("branches meet the trunk at 45° or less"));
        scene->undo();
        c->expect(findSupport(*trunkId).branches.size() == 2,
                  QStringLiteral("undo removes the last branch only"));
        scene->redo();
        key(Qt::Key_Escape, QString());
        c->expect(!supports->growing(), QStringLiteral("Esc stops E"));
        later(100);
    });
    steps->push_back([=] {
        // Edit: drag the tip a: only the contact point moves, the trunk stays.
        supports->setTool(QStringLiteral("edit"));
        supports->clearSelection();
        clickUp(0.3, 0.2, true);
        const core::Support start = findSupport(*trunkId);
        const auto b0 = built(*trunkId);
        const core::Vec3d mid = (b0.contactA + b0.tipA) * 0.5;
        // Diagonal side ray (the branches lie along +X, -X and +Y of the trunk).
        const bool began =
            supports->beginTipDrag(mid + core::Vec3d{35, -35, 0}, core::normalize(core::Vec3d{-1, 1, 0}));
        c->expect(began, QStringLiteral("press on the tip starts a contact drag"));
        if (began) {
            for (int k = 1; k <= 4; ++k) {
                const auto [o, d] = rayUp(0.3 + 0.5 * k, 0.2);
                supports->dragTip(o, d);
            }
            supports->endTipDrag(false);
        }
        auto b1 = built(*trunkId);
        c->expect(std::abs(b1.contactA.x - (center->x + 2.3)) < 0.05 &&
                      core::length(b1.trunkTop - b0.trunkTop) < 1e-6 &&
                      core::length(b1.tipA - b1.trunkTop) < 1e-6,
                  QStringLiteral("tip moved to %1, trunk stayed (%2 mm), cone to the trunk top")
                      .arg(b1.contactA.x - center->x)
                      .arg(core::length(b1.trunkTop - b0.trunkTop)));
        scene->undo();
        c->expect(findSupport(*trunkId) == start, QStringLiteral("one undo step for the contact drag"));
        // Trunk drag: the trunk moves, the contact points stay.
        const bool trunk = supports->beginTipDrag({b0.foot.x + 40, b0.foot.y, 4.0}, {-1, 0, 0});
        c->expect(trunk, QStringLiteral("press on the trunk starts a trunk drag"));
        if (trunk) {
            // The press hit the trunk capsule (radius 0.65) at x = trunk + 0.65; move the cursor 4 mm in +X.
            for (int k = 1; k <= 4; ++k) {
                supports->dragTip({b0.foot.x + 0.65 + k * 1.0, b0.foot.y, 4.0 + 50}, {0, 0, -1});
            }
            supports->endTipDrag(false);
        }
        b1 = built(*trunkId);
        const core::Support moved = findSupport(*trunkId);
        bool tipsStayed = moved.a == start.a && moved.branches.size() == start.branches.size();
        for (std::size_t k = 0; tipsStayed && k < moved.branches.size(); ++k) {
            tipsStayed = moved.branches[k].tip == start.branches[k].tip;
        }
        c->expect(
            std::abs(b1.trunkTop.x - b0.trunkTop.x - 4.0) < 0.05 && tipsStayed && b1.foot.x > b0.foot.x + 3.9,
            QStringLiteral("trunk moved %1 mm, contact points stayed").arg(b1.trunkTop.x - b0.trunkTop.x));
        c->expect(std::abs(b1.branches[0].node.x - b1.trunkTop.x) < 1e-6,
                  QStringLiteral("nodes moved with the trunk"));
        // A far trunk makes the main tip steep: warning color, counted, still sliced.
        supports->displayItems();
        QCoreApplication::processEvents();
        c->expect(supports->steepCount() >= 1 && hasStyle(Style::Steep),
                  QStringLiteral("steep parts counted (%1) and drawn").arg(supports->steepCount()));
        scene->undo();
        c->expect(findSupport(*trunkId) == start, QStringLiteral("one undo step for the trunk drag"));
        later(100);
    });
    steps->push_back([=] {
        // Free edit: handles at the trunk top and the nodes; drag a node down 3 mm, then above its branch.
        supports->setTool(QStringLiteral("free"));
        supports->clearSelection();
        clickUp(0.3, 0.2, true);
        supports->displayItems();
        const auto hs = supports->handles();
        const core::Support start = findSupport(*trunkId);
        c->expect(
            hs.size() == 1 + start.branches.size() && hs[0].trunkTop,
            QStringLiteral("handles: trunk top + %1 nodes (%2)").arg(start.branches.size()).arg(hs.size()));
        const auto b0 = built(*trunkId);
        const core::Vec3d node = b0.branches[0].node;
        bool began = supports->beginTipDrag({}, {0, 0, -1}, 1);
        c->expect(began, QStringLiteral("node handle drag"));
        if (began) {
            supports->dragTip({node.x + 40, node.y, node.z - 3.0}, {-1, 0, 0});
            supports->endTipDrag(false);
        }
        double depth = findSupport(*trunkId).branches[0].nodeDepth;
        c->expect(std::abs(depth - start.branches[0].nodeDepth - 3.0) < 0.01,
                  QStringLiteral("node lowered 3 mm (%1)").arg(depth - start.branches[0].nodeDepth));
        scene->undo();
        c->expect(findSupport(*trunkId) == start, QStringLiteral("one undo step for the node drag"));
        began = supports->beginTipDrag({}, {0, 0, -1}, 1);
        if (began) {
            supports->dragTip({node.x + 40, node.y, node.z + 30.0}, {-1, 0, 0});
            supports->endTipDrag(false);
        }
        const auto b1 = built(*trunkId);
        c->expect(b1.branches[0].node.z <= b1.branches[0].end.z - 0.5 + 1e-6 &&
                      b1.problem == core::SupportProblem::None,
                  QStringLiteral("node stops below its branch start"));
        scene->undo();
        // The trunk top (one point with the end of the main tip's cone) moves up and down; it stops just
        // below the contact point.
        began = supports->beginTipDrag({}, {0, 0, -1}, 0);
        if (began) {
            supports->dragTip({b0.trunkTop.x + 40, b0.trunkTop.y, b0.trunkTop.z + 1.0}, {-1, 0, 0});
        }
        auto b2 = built(*trunkId);
        c->expect(
            began && std::abs(b2.trunkTop.z - b0.trunkTop.z - 1.0) < 0.01 &&
                core::length(b2.tipA - b2.trunkTop) < 1e-6 && b2.problem == core::SupportProblem::None,
            QStringLiteral("trunk top up 1 mm (%1), the cone ends there").arg(b2.trunkTop.z - b0.trunkTop.z));
        if (began) {
            supports->dragTip({b0.trunkTop.x + 40, b0.trunkTop.y, b0.trunkTop.z + 30.0}, {-1, 0, 0});
            supports->endTipDrag(false);
        }
        b2 = built(*trunkId);
        c->expect(began && std::abs(b2.trunkTop.z - (b2.contactA.z - core::kMinTipDrop)) < 1e-6,
                  QStringLiteral("trunk top stops below the contact (%1 vs %2)")
                      .arg(b2.trunkTop.z)
                      .arg(b2.contactA.z));
        scene->undo();
        c->expect(findSupport(*trunkId) == start, QStringLiteral("one undo step for the trunk top drag"));
        // Select a branch by its tip and remove it with X.
        const auto& br = b0.branches[1];
        const core::Vec3d tipMid = (br.contact + br.end) * 0.5;
        supports->click(tipMid + core::Vec3d{0, 50, 0}, {0, -1, 0}, false);
        c->expect(supports->branchSelected(), QStringLiteral("click on a branch tip selects the branch"));
        key(Qt::Key_X, QStringLiteral("x"));
        const auto after = findSupport(*trunkId);
        c->expect(after.id == *trunkId && after.branches.size() == start.branches.size() - 1,
                  QStringLiteral("X removed only the branch (%1 left)").arg(after.branches.size()));
        scene->undo();
        later(100);
    });
    steps->push_back([=] {
        // G moves the whole tree; slicing includes the branches.
        supports->setTool(QStringLiteral("edit"));
        supports->clearSelection();
        clickUp(0.3, 0.2, true);
        const core::Support start = findSupport(*trunkId);
        const auto b0 = built(*trunkId);
        {
            const auto [o, d] = rayUp(0.3, 0.2);
            supports->hover(o, d);
        }
        supports->startMove();
        c->expect(supports->moving(), QStringLiteral("G started"));
        for (int k = 1; k <= 3; ++k) {
            const auto [o, d] = rayUp(0.3 + k, 0.2);
            supports->hover(o, d);
        }
        supports->confirmMove();
        const auto b1 = built(*trunkId);
        bool all = b1.branches.size() == b0.branches.size() &&
                   std::abs(b1.contactA.x - b0.contactA.x - 3.0) < 0.3 &&
                   std::abs(b1.trunkTop.x - b0.trunkTop.x - 3.0) < 0.3;
        for (std::size_t k = 0; all && k < b1.branches.size(); ++k) {
            all = std::abs(b1.branches[k].contact.x - b0.branches[k].contact.x - 3.0) < 0.5;
        }
        c->expect(
            all, QStringLiteral("G moved the trunk and all tips (%1 mm)").arg(b1.contactA.x - b0.contactA.x));
        scene->undo();
        c->expect(findSupport(*trunkId) == start, QStringLiteral("one undo step for G"));
        auto triangles = [=] {
            std::size_t n = 0;
            for (const auto& m : supports->sliceMeshes()) {
                n += m->triangleCount();
            }
            return n;
        };
        const std::size_t withBranches = triangles();
        core::Support bare = start;
        bare.branches.clear();
        scene->scene().setSupports({{objId(), bare}});
        scene->supportsEdited();
        const std::size_t without = triangles();
        c->expect(
            withBranches > without,
            QStringLiteral("sliced geometry includes the branches (%1 > %2)").arg(withBranches).arg(without));
        scene->undo();
        viewport->fitView();
        later(300);
    });
    QTimer::singleShot(0, window, [next] { (*next)(); });
}

#include "hollowcontroller.h"

void runHollowSelfTest(QQuickWindow* window, SceneController* scene, ResinController* resins,
                       SliceController* slicing, ProjectController* project, const QString& screenshot)
{
    namespace core = resintinker::core;
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    HollowController* hollow = HollowController::instance();
    SupportController* supports = SupportController::instance();
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-hollow: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-hollow:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(30, window, *poll);
            }
        };
        (*poll)();
    };
    auto center = std::make_shared<core::Vec3d>();
    auto radius = std::make_shared<double>(0);
    auto object = [=]() -> const core::SceneObject& { return scene->scene().objects()[0]; };
    auto holes = [=] {
        const auto& o = object();
        return o.hollow ? o.hollow->holes : std::vector<core::DrainHole>{};
    };
    auto worldOf = [=](const core::SupportTip& t) {
        const auto w = scene->worldTransform(object());
        return w.linear * t.point + w.translation;
    };
    // A ray from outside toward the center along `dir` at height dz (relative to the center).
    auto clickFrom = [=](core::Vec3d dir, double dz, bool ctrl = false) {
        const core::Vec3d o = *center + core::Vec3d{0, 0, dz} - dir * 100.0;
        hollow->click(o, dir, ctrl);
    };
    auto checked = [=](int expected) {
        return [=] {
            return hollow->checked() && !hollow->checking() && int(hollow->trapped().size()) == expected;
        };
    };
    auto checkStart = std::make_shared<QElapsedTimer>();
    auto saved = std::make_shared<core::HollowState>();
    const QString projectPath = QFileInfo(screenshot).absolutePath() + QStringLiteral("/hollow.rtproj");
    auto ringArea = std::make_shared<double>(0);

    steps->push_back([=] {
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model loaded"));
    });
    steps->push_back([=] {
#if !defined(NDEBUG) || defined(RESINTINKER_SANITIZERS_BUILD)
        resins->setField(QStringLiteral("layerHeightMm"), 0.2);
        resins->setField(QStringLiteral("antiAliasing"), 1);
#else
        (void)resins;
#endif
        c->expect(hollow && supports, QStringLiteral("controllers"));
        window->setProperty("mode", QStringLiteral("hollow"));
        c->expect(hollow->active() && !supports->active(), QStringLiteral("Hollow mode"));
        c->expect(hollow->hasTarget() && !hollow->hollowEnabled(),
                  QStringLiteral("single model is the target"));
        const auto w = scene->worldTransform(object());
        *center = (w.bounds.min + w.bounds.max) * 0.5;
        *radius = (w.bounds.max.x - w.bounds.min.x) * 0.5;
        waitFor([=] { return supports->placed().has_value(); }, 20000, QStringLiteral("BVH prepared"));
    });
    // Hollow on (one undo step), then the automatic check finds the closed cavity (the sphere stands on the
    // plate).
    steps->push_back([=] {
        hollow->setHollowEnabled(true);
        c->expect(object().hollowed() && hollow->hollowEnabled(), QStringLiteral("Hollow on"));
        c->expect(scene->models()->data(scene->models()->index(0), ModelListModel::HollowedRole).toBool(),
                  QStringLiteral("model list marks the hollowed model"));
        scene->undo();
        c->expect(!object().hollowed(), QStringLiteral("undo: solid again"));
        scene->redo();
        c->expect(object().hollowed(), QStringLiteral("redo: hollow"));
        checkStart->start();
        later(100);
    });
    steps->push_back([=] {
        c->expect(hollow->checking(), QStringLiteral("check pending after a change"));
        waitFor(checked(1), 30000, QStringLiteral("one closed cavity without holes"));
    });
    steps->push_back([=] {
        qInfo("self-test-hollow: trapped check in %lld ms (incl. %d ms debounce), %.0f mm³",
              checkStart->elapsed(), HollowController::kDebounceMs, hollow->trapped()[0].volumeMm3);
        // Select tool (default): a click selects the model without a hole, empty space clears the selection.
        auto* addButton = window->findChild<QObject*>(QStringLiteral("addHole"));
        c->expect(!hollow->adding() && addButton && !addButton->property("checked").toBool(),
                  QStringLiteral("Select tool by default"));
        scene->clearSelection();
        clickFrom({-1, 0, 0}, 0);
        c->expect(holes().empty() && scene->scene().selection().size() == 1 && !hollow->stale(),
                  QStringLiteral("Select click selects the model, no hole"));
        hollow->click(*center + core::Vec3d{0, 200, 0}, {0, 1, 0}, false); // pointing away from the model
        c->expect(scene->scene().selection().empty(),
                  QStringLiteral("empty click clears the model selection"));
        // Add hole (H): sticky, Esc leaves it.
        hollow->toggleAdding();
        c->expect(hollow->adding() && addButton && addButton->property("checked").toBool(),
                  QStringLiteral("H turns Add hole on"));
        // The preview under the cursor is exactly the hole a click adds.
        hollow->hover(*center - core::Vec3d{-1, 0, 0} * 100.0, {-1, 0, 0});
        const auto shown = hollow->preview();
        c->expect(shown.has_value(), QStringLiteral("hole preview under the cursor"));
        // A hole on the side reaches the cavity (depth = wall + 1 mm).
        clickFrom({-1, 0, 0}, 0);
        if (shown && !holes().empty()) {
            const auto w = scene->worldTransform(object());
            const auto cyl = core::holeCylinders(holes()[0], w.linear, w.translation).front();
            c->expect(core::length(cyl.a - shown->a) < 1e-6 && core::length(cyl.b - shown->b) < 1e-6 &&
                          std::abs(cyl.radius - shown->radius) < 1e-9,
                      QStringLiteral("placed hole matches its preview"));
        }
        c->expect(!hollow->preview(), QStringLiteral("no preview over the new hole (a click selects it)"));
        auto* viewport = window->findChild<ViewportItem*>(QStringLiteral("viewport"));
        c->expect(hollow->stale() && viewport && viewport->trappedMarkersShown() &&
                      hollow->markerPositions().size() == 1,
                  QStringLiteral("stale cavity marker kept while re-checking"));
        const auto hs = holes();
        c->expect(hs.size() == 1, QStringLiteral("hole placed (%1)").arg(hs.size()));
        c->expect(hollow->selectedCount() == 1, QStringLiteral("new hole selected"));
        if (!hs.empty()) {
            const core::Vec3d p = worldOf(hs[0].at);
            c->expect(std::abs(p.x - (center->x + *radius)) < 0.5 && std::abs(p.z - center->z) < 0.5,
                      QStringLiteral("hole at the clicked point"));
            c->expect(std::abs(hs[0].depth - 3.0) < 1e-9 && std::abs(hs[0].diameter - 3.0) < 1e-9,
                      QStringLiteral("default diameter and depth"));
        }
        waitFor(checked(0), 30000, QStringLiteral("hole opens the cavity"));
    });
    // Selection by click, X, undo.
    steps->push_back([=] {
        hollow->clearSelection();
        clickFrom({-1, 0, 0}, 0);
        c->expect(holes().size() == 1 && hollow->selectedCount() == 1,
                  QStringLiteral("click on the hole selects it (no new hole)"));
        hollow->deleteSelected();
        c->expect(holes().empty(), QStringLiteral("X removes the hole"));
        scene->undo();
        c->expect(holes().size() == 1, QStringLiteral("undo brings the hole back"));
        // Drag along the surface: one undo step.
        hollow->clearSelection();
        clickFrom({-1, 0, 0}, 0);
        const core::DrainHole before = holes()[0];
        const core::Vec3d o0 = *center + core::Vec3d{100, 0, 0};
        c->expect(hollow->beginDrag(o0, {-1, 0, 0}), QStringLiteral("drag starts on the selected hole"));
        for (int k = 1; k <= 5; ++k) {
            hollow->drag(o0 + core::Vec3d{0, 2.0 * k, 0}, {-1, 0, 0});
        }
        hollow->endDrag(false);
        const core::Vec3d moved = worldOf(holes()[0].at);
        c->expect(std::abs(moved.y - (center->y + 10.0)) < 0.5, QStringLiteral("hole followed the drag"));
        scene->undo();
        c->expect(holes()[0] == before, QStringLiteral("one undo step for the drag"));
        // Tilt with the handle at the end of the tail: looking along the axis, the handle moved sideways by
        // L·tan 30° turns the hole 30° about its contact point; far away it stops at the tilt limit.
        const auto hs = hollow->handles();
        c->expect(hs.size() == 1, QStringLiteral("rotation handle of the selected hole"));
        if (!hs.empty()) {
            const core::Vec3d n{1, 0, 0};
            const double len = 0.5 + core::holeTailLength(holes()[0]);
            auto axisAngle = [=] {
                const auto w = scene->worldTransform(object());
                core::Vec3d contact, axis;
                core::holeFrame(holes()[0], w.linear, w.translation, contact, axis);
                return std::acos(std::clamp(core::dot(axis, n), -1.0, 1.0)) * 180.0 / M_PI;
            };
            c->expect(hollow->beginRotate(0, n * -1.0), QStringLiteral("rotation starts on the handle"));
            const core::Vec3d target = hs[0].world + core::Vec3d{0, len * std::tan(30.0 * M_PI / 180.0), 0};
            hollow->drag(target + n * 100.0, n * -1.0);
            hollow->endDrag(false);
            c->expect(std::abs(axisAngle() - 30.0) < 1.0,
                      QStringLiteral("hole tilted 30° (%1°)").arg(axisAngle()));
            c->expect(worldOf(holes()[0].at) == worldOf(before.at),
                      QStringLiteral("tilt keeps the contact point"));
            hollow->beginRotate(0, n * -1.0);
            hollow->drag(hollow->handles()[0].world + core::Vec3d{0, 0, 200} + n * 100.0, n * -1.0);
            hollow->endDrag(false);
            c->expect(std::abs(axisAngle() - core::HollowState::kMaxTiltDeg) < 1.0,
                      QStringLiteral("tilt limited to %1° (%2°)")
                          .arg(core::HollowState::kMaxTiltDeg)
                          .arg(axisAngle()));
            hollow->resetDirection();
            c->expect(!holes()[0].axis, QStringLiteral("Reset direction"));
            scene->undo();
            scene->undo();
            c->expect(std::abs(axisAngle() - 30.0) < 1.0, QStringLiteral("one undo step per tilt"));
            scene->undo();
            c->expect(holes()[0] == before, QStringLiteral("undo back to the untilted hole"));
        }
        // Rotation: the hole stays on the same model point.
        core::Placement p = object().placement;
        p.rotationDeg.x += 90;
        scene->scene().setPlacement(object().id, p);
        scene->supportsEdited();
        const core::Vec3d rotated = worldOf(holes()[0].at);
        const auto w = scene->worldTransform(object());
        const core::Vec3d mid = (w.bounds.min + w.bounds.max) * 0.5;
        c->expect(std::abs(core::length(rotated - mid) - *radius) < 0.5 && std::abs(rotated.x - mid.x) > 25,
                  QStringLiteral("hole follows the rotation"));
        scene->undo();
        // Remove the side hole: closed again.
        hollow->clearSelection();
        clickFrom({-1, 0, 0}, 0);
        hollow->deleteSelected();
        waitFor(checked(1), 30000, QStringLiteral("closed again without the hole"));
    });
    // Model on the plate: a hole in the bottom is closed by the plate until a channel leads to the side.
    steps->push_back([=] {
        clickFrom({0, 0, 1}, 0);
        c->expect(holes().size() == 1 && worldOf(holes()[0].at).z < 1.0, QStringLiteral("bottom hole"));
        {
            // Drag the bottom hole from below (through the plate) and back: it slides along the bottom.
            const core::DrainHole before = holes()[0];
            const core::Vec3d o0 = *center - core::Vec3d{0, 0, 100};
            c->expect(hollow->beginDrag(o0, {0, 0, 1}), QStringLiteral("bottom hole drag starts from below"));
            hollow->drag(o0 + core::Vec3d{3, 0, 0}, {0, 0, 1});
            hollow->endDrag(false);
            c->expect(std::abs(worldOf(holes()[0].at).x - (center->x + 3)) < 0.3,
                      QStringLiteral("bottom hole dragged (x %1)").arg(worldOf(holes()[0].at).x - center->x));
            // From above, through the model: the bottom hole stays on the bottom.
            c->expect(hollow->beginDrag(o0 + core::Vec3d{3, 0, 0}, {0, 0, 1}),
                      QStringLiteral("bottom hole drag again"));
            hollow->drag(*center + core::Vec3d{-3, 0, 100}, {0, 0, -1});
            hollow->endDrag(false);
            c->expect(worldOf(holes()[0].at).z < 1.0 &&
                          std::abs(worldOf(holes()[0].at).x - (center->x - 3)) < 0.3,
                      QStringLiteral("dragged from above, the bottom hole stays on the bottom"));
            scene->undo();
            scene->undo();
            c->expect(!holes().empty() && holes()[0] == before, QStringLiteral("bottom hole drags undone"));
        }
        later(100);
    });
    steps->push_back([=] { waitFor(checked(1), 30000, QStringLiteral("bottom hole alone stays closed")); });
    steps->push_back([=] {
        hollow->startGrow();
        c->expect(hollow->growing(), QStringLiteral("E: channel tool"));
        // Off the model: a channel preview toward the cursor, a click adds nothing.
        const core::Vec3d away = *center + core::Vec3d{-200, 0, 0};
        hollow->hover(away + core::Vec3d{0, 0, 50}, {0, 0, -1});
        c->expect(hollow->preview().has_value(), QStringLiteral("channel preview off the model"));
        hollow->click(away + core::Vec3d{0, 0, 50}, {0, 0, -1}, false);
        c->expect(!holes().empty() && holes()[0].channels.empty(),
                  QStringLiteral("click off the model adds nothing"));
        // Over the model: the preview is the channel a click adds, from the hole's mouth.
        const core::Vec3d o = *center + core::Vec3d{0, 0, -(center->z - 3.0)} - core::Vec3d{1, 0, 0} * 100.0;
        hollow->hover(o, {1, 0, 0});
        const auto shown = hollow->preview();
        clickFrom({1, 0, 0}, -(center->z - 3.0)); // the -X side, 3 mm above the plate
        hollow->stopGrow();
        c->expect(!holes().empty() && holes()[0].channels.size() == 1, QStringLiteral("channel added"));
        if (shown && !holes().empty() && holes()[0].channels.size() == 1) {
            const auto w = scene->worldTransform(object());
            const auto cyls = core::holeCylinders(holes()[0], w.linear, w.translation);
            core::Vec3d contact, axis;
            core::holeFrame(holes()[0], w.linear, w.translation, contact, axis);
            c->expect(core::length(cyls[1].a - shown->a) < 1e-6 && core::length(cyls[1].b - contact) < 1e-6,
                      QStringLiteral("channel matches its preview and starts at the hole's mouth"));
        } else {
            c->expect(false, QStringLiteral("channel preview over the model"));
        }
        c->expect(!hollow->preview(), QStringLiteral("no preview after E stops"));
        waitFor(checked(0), 30000, QStringLiteral("channel opens the cavity"));
    });
    // Real slice: a ring in the middle layer, no closed cavity.
    steps->push_back([=] {
        slicing->slice();
        waitFor([=] { return !slicing->busy() && slicing->hasResult(); }, 120000, QStringLiteral("sliced"));
    });
    steps->push_back([=] {
        const auto r = slicing->result();
        const auto& layer = r->layers[std::size_t(std::lround(center->z / r->layerHeightMm))];
        const double area = layer.litPixels() * r->pixelWidthMm * r->pixelDepthMm;
        const double outer = M_PI * *radius * *radius, inner = M_PI * (*radius - 2) * (*radius - 2);
        c->expect(
            std::abs(area - (outer - inner)) < 0.1 * (outer - inner),
            QStringLiteral("middle layer is a 2 mm ring (%1 mm², expected %2)").arg(area).arg(outer - inner));
        c->expect(slicing->stats().value(QStringLiteral("trapped")).toInt() == 0,
                  QStringLiteral("no closed cavity in the slice"));
        *ringArea = area;
        // Infill: the section appears with Hollow on; on/off is one undo step; values are clamped; estimate.
        QQuickItem* section = findItem(window->contentItem(), QStringLiteral("infillSection"));
        c->expect(section && section->isVisible(), QStringLiteral("Infill section shown while Hollow is on"));
        c->expect(!hollow->infillEnabled(), QStringLiteral("Infill off by default"));
        hollow->setInfillEnabled(true);
        c->expect(object().hollow->infill.enabled && hollow->infillEnabled(), QStringLiteral("Infill on"));
        c->near(hollow->infillCell(), 8.0, QStringLiteral("default cell size"));
        c->near(hollow->infillStrut(), 1.2, QStringLiteral("default strut diameter"));
        c->expect(hollow->infillBraces(), QStringLiteral("cross braces on by default"));
        c->near(hollow->infillShare(), 0.118, QStringLiteral("estimate with braces"), 0.01);
        hollow->setInfillBraces(false);
        c->near(hollow->infillShare(), 0.018, QStringLiteral("estimate, pillars only"), 0.005);
        scene->undo();
        c->expect(hollow->infillBraces(), QStringLiteral("braces change undone"));
        scene->undo();
        c->expect(!hollow->infillEnabled(), QStringLiteral("Infill on undone"));
        hollow->setInfillEnabled(true);
        hollow->setInfillStrut(10.0);
        c->expect(hollow->infillStrut() < hollow->infillCell() * 0.5,
                  QStringLiteral("strut clamped below half the cell (%1 mm)").arg(hollow->infillStrut()));
        hollow->setInfillStrut(1.2);
        c->expect(slicing->outdated(), QStringLiteral("infill marks the slice outdated"));
        slicing->slice();
        waitFor([=] { return !slicing->busy() && slicing->hasResult() && !slicing->outdated(); }, 120000,
                QStringLiteral("sliced with infill"));
    });
    steps->push_back([=] {
        const auto r = slicing->result();
        const auto& layer = r->layers[std::size_t(std::lround(center->z / r->layerHeightMm))];
        const double area = layer.litPixels() * r->pixelWidthMm * r->pixelDepthMm;
        const double inner = M_PI * (*radius - 2) * (*radius - 2);
        c->expect(
            area > *ringArea + 0.04 * inner,
            QStringLiteral("lattice in the middle layer (%1 mm², ring %2 mm²)").arg(area).arg(*ringArea));
        c->expect(slicing->stats().value(QStringLiteral("trapped")).toInt() == 0,
                  QStringLiteral("the lattice closes no cavity"));
        later(0);
    });
    // Through: a hole on the +Y side reaches the Hollow cavity (depth ≈ wall), the offset adds to it.
    steps->push_back([=] {
        hollow->clearSelection();
        hollow->setHoleThrough(true);
        hollow->setHoleOffset(0);
        QQuickItem* throughButton = findItem(window->contentItem(), QStringLiteral("depthThrough"));
        c->expect(throughButton && throughButton->property("checked").toBool(),
                  QStringLiteral("Through selected in the panel"));
        hollow->setAdding(true);
        const std::size_t before = holes().size();
        hollow->hover(*center + core::Vec3d{0, 100, 0}, {0, -1, 0});
        const auto shown = hollow->preview();
        clickFrom({0, -1, 0}, 0);
        hollow->setAdding(false);
        const auto hs = holes();
        c->expect(hs.size() == before + 1 && hs.back().through, QStringLiteral("Through hole placed"));
        if (hs.size() == before + 1) {
            const auto w = scene->worldTransform(object());
            bool found = false;
            const core::DrainHole r = hollow->resolved(object(), hs.back(), w.linear, &found);
            c->expect(found && std::abs(r.depth - 2.0) < 0.2,
                      QStringLiteral("Through depth reaches the cavity (%1 mm, wall 2 mm)").arg(r.depth));
            c->expect(hollow->activeDepth().startsWith(QStringLiteral("Through")),
                      QStringLiteral("panel shows the found depth (%1)").arg(hollow->activeDepth()));
            const auto cyl = core::holeCylinders(r, w.linear, w.translation).front();
            c->expect(shown && core::length(cyl.b - shown->b) < 1e-6,
                      QStringLiteral("preview shows the found depth"));
            // Panel changes apply to the selected hole at once (no Apply button).
            hollow->setHoleOffset(1.0);
            const core::DrainHole r2 = hollow->resolved(object(), holes().back(), w.linear);
            c->expect(holes().back().offset == 1.0 && std::abs(r2.depth - (r.depth + 1.0)) < 1e-6,
                      QStringLiteral("offset +1 mm applied at once (%1 mm)").arg(r2.depth));
            // Slider drag: live, one undo step back to +1 mm.
            hollow->dragOffset(0.5);
            hollow->dragOffset(2.0);
            hollow->offsetDragEnded();
            c->expect(holes().back().offset == 2.0, QStringLiteral("slider drag applied live"));
            scene->undo();
            c->expect(holes().back().offset == 1.0 && hollow->holeOffset() == 1.0,
                      QStringLiteral("slider drag is one undo step, the panel follows (%1)")
                          .arg(holes().back().offset));
            QQuickItem* depthField = findItem(window->contentItem(), QStringLiteral("hollow_depth"));
            QQuickItem* offsetField = findItem(window->contentItem(), QStringLiteral("hollow_offset"));
            c->expect(depthField && !depthField->isVisible() && offsetField && offsetField->isVisible(),
                      QStringLiteral("Through shows Offset, hides Depth"));
        }
        later(100);
    });
    // Hollow off: the holes are still cut (the Through hole now finds nothing within 30 mm and is 30 mm deep).
    steps->push_back([=] {
        hollow->setHollowEnabled(false);
        c->expect(hollow->activeDepth().contains(QStringLiteral("no inner surface")),
                  QStringLiteral("not-found note without Hollow (%1)").arg(hollow->activeDepth()));
        slicing->slice();
        waitFor([=] { return !slicing->busy() && slicing->hasResult() && !slicing->outdated(); }, 120000,
                QStringLiteral("sliced without Hollow"));
    });
    steps->push_back([=] {
        const auto r = slicing->result();
        const double z = center->z;
        const auto& layer = r->layers[std::size_t(std::lround(z / r->layerHeightMm))];
        const auto px = [&](double x, double y) {
            return layer.pixel(int((x + r->width * r->pixelWidthMm * 0.5) / r->pixelWidthMm),
                               int((y + r->height * r->pixelDepthMm * 0.5) / r->pixelDepthMm));
        };
        c->expect(px(center->x, center->y + *radius - 1.0) == 0,
                  QStringLiteral("hole cut in the solid model's layer"));
        c->expect(px(center->x, center->y - *radius * 0.5) == 255, QStringLiteral("rest of the model solid"));
        scene->undo(); // Hollow on again
        c->expect(object().hollowed(), QStringLiteral("undo: Hollow on again"));
        hollow->clearSelection(); // panel back to Manual for new holes, without touching the Through hole
        hollow->setHoleThrough(false);
        hollow->setHoleOffset(0);
        *saved = *object().hollow;
        project->saveAs(QUrl::fromLocalFile(projectPath));
        waitFor([=] { return !project->busy(); }, 20000, QStringLiteral("project saved"));
    });
    steps->push_back([=] {
        hollow->setHollowEnabled(false);
        project->open(QUrl::fromLocalFile(projectPath));
        waitFor(
            [=] {
                return !project->busy() && scene->scene().objects().size() == 1 && object().hollow &&
                       object().hollowed() && supports->placed().has_value();
            },
            20000, QStringLiteral("project reopened (BVH ready for picking)"));
    });
    steps->push_back([=] {
        c->expect(*object().hollow == *saved, QStringLiteral("hollow settings, holes and infill round trip"));
        c->expect(object().hollow->infill.enabled, QStringLiteral("infill reopened"));
        // X: the hole while one is selected; never the model in the Hollow mode (only in Transform).
        auto* xModels = window->findChild<QObject*>(QStringLiteral("deleteModelsShortcut"));
        c->expect(xModels != nullptr, QStringLiteral("X shortcut for models"));
        if (xModels) {
            hollow->clearSelection();
            scene->selectObject(object().id, Qt::NoModifier);
            c->expect(!xModels->property("enabled").toBool(),
                      QStringLiteral("no X for models in the Hollow mode"));
            window->setProperty("mode", QStringLiteral("transform"));
            scene->selectObject(object().id, Qt::NoModifier);
            c->expect(xModels->property("enabled").toBool(),
                      QStringLiteral("X for models in the Transform mode"));
            QMetaObject::invokeMethod(xModels, "activated");
            c->expect(scene->scene().objects().empty(), QStringLiteral("X removes the model"));
            scene->undo();
            c->expect(scene->scene().objects().size() == 1, QStringLiteral("undo brings the model back"));
            window->setProperty("mode", QStringLiteral("hollow"));
        }
        // Esc leaves Add hole (after the selection is gone), and leaving the mode resets the tool.
        hollow->setAdding(true);
        hollow->clearSelection();
        hollow->cancel();
        c->expect(!hollow->adding(), QStringLiteral("Esc leaves Add hole"));
        hollow->setAdding(true);
        // Supports: none where the whole contact patch falls into the bottom hole, one just beside it.
        window->setProperty("mode", QStringLiteral("supports"));
        c->expect(!hollow->adding(), QStringLiteral("leaving the Hollow mode resets Add hole"));
        waitFor([=] { return supports->placed().has_value(); }, 20000, QStringLiteral("BVH prepared again"));
    });
    steps->push_back([=] {
        supports->click(*center - core::Vec3d{0, 0, 100}, {0, 0, 1}, false);
        c->expect(supports->supportCount() == 0, QStringLiteral("no support inside the drain hole"));
        supports->click(*center + core::Vec3d{5, 0, -100}, {0, 0, 1}, false);
        c->expect(supports->supportCount() == 1, QStringLiteral("support beside the drain hole"));
        later(300);
    });
    (*next)();
}

#include "resintinker/core/contours.hpp"

void runViewportToolsSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                              SupportController* supports, const QString& model, const QString& screenshot)
{
    namespace core = resintinker::core;
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    Preferences* prefs = Preferences::instance();
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-viewport-tools: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-viewport-tools:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(10, window, *poll);
            }
        };
        (*poll)();
    };
    auto pixelAt = [=](QPointF viewportPos) {
        const QImage img = window->grabWindow();
        const QPointF p = viewport->mapToScene(viewportPos) * window->devicePixelRatio();
        return img.pixelColor(p.toPoint());
    };
    auto hover = [=](QPointF pos) {
        QHoverEvent e(QEvent::HoverMove, pos, viewport->mapToGlobal(pos), pos);
        QCoreApplication::sendEvent(viewport, &e);
    };
    auto near = [](core::Vec3 a, core::Vec3 b, float eps) { return core::length(a - b) < eps; };
    const QPointF mid(viewport->width() / 2, viewport->height() / 2);
    const QPointF probe = mid + QPointF(30, 20); // off the orbit center marker
    auto uploads = std::make_shared<quint64>(0);
    auto center = std::make_shared<core::Vec3>();
    auto hoverClock = std::make_shared<QElapsedTimer>();
    auto area = std::make_shared<double>(0.0);

    steps->push_back([=] {
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model loaded"));
    });
    steps->push_back([=] {
        auto* slider = window->findChild<QQuickItem*>(QStringLiteral("layerRange"));
        c->expect(slider && slider->isVisible(), QStringLiteral("layer range slider shown with a model"));
        c->expect(!viewport->clipActive() && viewport->clipLowLayer() == 0 &&
                      viewport->clipHighLayer() == viewport->layerCount(),
                  QStringLiteral("no clip at start"));
        const double top = scene->boundsOf({}).max.z;
        c->expect(std::abs(viewport->layerCount() * viewport->layerHeight() - top) <= viewport->layerHeight() + 1e-6,
                  QStringLiteral("layer count covers the model (%1 × %2 mm, top %3)")
                      .arg(viewport->layerCount())
                      .arg(viewport->layerHeight())
                      .arg(top));
        *center = viewport->camera().orbitCenter();
        // View cube: Top looks straight down, +Y up on the screen; the orbit center stays.
        viewport->turnView(0, 0, 1);
        waitFor([=] { return !viewport->turning(); }, 3000, QStringLiteral("turn to Top finished"));
    });
    steps->push_back([=] {
        const auto& cam = viewport->camera();
        c->expect(near(cam.forward(), {0, 0, -1}, 1e-3f) && near(cam.up(), {0, 1, 0}, 1e-3f),
                  QStringLiteral("Top: looking down with +Y up"));
        c->expect(near(cam.orbitCenter(), *center, 1e-3f), QStringLiteral("turn keeps the orbit center"));
        *uploads = viewport->vertexUploads(); // the model is shown by now
        later(1500); // the orbit center marker hides
    });
    // Clip the upper half: from the top, the middle of the model shows the cap color.
    steps->push_back([=] {
        const QColor whole = pixelAt(probe);
        const int half = viewport->layerCount() / 2;
        viewport->setClipLayers(0, half);
        c->expect(viewport->clipActive() && viewport->clipHighLayer() == half, QStringLiteral("clip set"));
        const auto clip = ViewportItem::viewClip();
        c->expect(clip && std::abs(clip->high - half * viewport->layerHeight()) < 1e-9,
                  QStringLiteral("view clip at the handle height"));
        QTimer::singleShot(200, window, [=] {
            const QColor cut = pixelAt(probe);
            qInfo("self-test-viewport-tools: center pixel whole %s, cut %s", qPrintable(whole.name()),
                  qPrintable(cut.name()));
            c->expect(cut != whole && cut.red() > 200 && cut.green() > 100 && cut.green() < 180 && cut.blue() < 100,
                      QStringLiteral("cap color in the cut (%1)").arg(cut.name()));
            (*next)();
        });
    });
    // Picking goes through the cut part: a ray from above hits below the cut height.
    steps->push_back([=] {
        const auto placed = supports->placed(true);
        c->expect(placed.has_value(), QStringLiteral("BVHs ready"));
        if (placed) {
            const core::Vec3d o{center->x, center->y, 500}, d{0, 0, -1};
            const auto full = core::castRay(*placed, o, d);
            const auto clipped = core::castRay(*placed, o, d, ViewportItem::viewClip());
            const double high = ViewportItem::viewClip()->high;
            c->expect(full && full->world.z > high, QStringLiteral("unclipped ray hits above the cut"));
            c->expect(clipped && clipped->world.z <= high + 1e-6,
                      QStringLiteral("clipped ray hits below the cut (%1 ≤ %2)")
                          .arg(clipped ? clipped->world.z : -1)
                          .arg(high));
            // Section under the cursor on the cut surface: area of that layer.
            hover(QPointF(4, 4)); // empty space first (the window system may have hovered already)
            c->expect(!viewport->sectionVisible(), QStringLiteral("no section over empty space"));
            hoverClock->start();
            hover(probe);
        }
        waitFor(
            [=] {
                if (!viewport->sectionVisible()) {
                    return false;
                }
                *area = static_cast<double>(hoverClock->nsecsElapsed()) / 1e6;
                return true;
            },
            2000, QStringLiteral("section shown on hover"));
    });
    steps->push_back([=] {
        const double ms = *area;
        qInfo("self-test-viewport-tools: section shown after %.1f ms, area %.1f mm², layer %d", ms,
              viewport->sectionArea(), viewport->sectionLayer());
        const int high = viewport->clipHighLayer();
        c->expect(viewport->sectionLayer() == high - 1, QStringLiteral("hovered layer is the top kept layer (%1, %2)")
                                                            .arg(viewport->sectionLayer())
                                                            .arg(high - 1));
        // The area matches the contour of that layer computed directly.
        std::vector<core::ContourSegment> segs;
        const auto& o = scene->scene().objects().front();
        const auto w = scene->worldTransform(o);
        core::sliceContours(*o.mesh, w.linear, w.translation, (viewport->sectionLayer() + 0.5) * viewport->layerHeight(),
                            segs);
        *area = core::contourArea(segs);
        c->expect(*area > 1.0 && std::abs(viewport->sectionArea() - *area) < 1e-6 * *area + 1e-9,
                  QStringLiteral("section area %1 = layer area %2").arg(viewport->sectionArea()).arg(*area));
        c->expect(!viewport->sectionText().isEmpty(), QStringLiteral("section label text"));
        // Speed budget (local release runs only).
#if defined(NDEBUG) && !defined(RESINTINKER_SANITIZERS_BUILD)
        if (!onCi()) {
            c->expect(ms < 50.0, QStringLiteral("section within 50 ms (%1 ms)").arg(ms));
        }
#endif
        // Navigation hides it; empty space hides it.
        QWheelEvent wheel(mid, viewport->mapToGlobal(mid), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                          Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(viewport, &wheel);
        c->expect(!viewport->sectionVisible(), QStringLiteral("wheel hides the section"));
        hover(QPointF(4, 4));
        c->expect(!viewport->sectionVisible(), QStringLiteral("no section over empty space"));
        // The switch turns it off.
        prefs->setViewCursorSection(false);
        hover(mid);
        later(150);
    });
    steps->push_back([=] {
        c->expect(!viewport->sectionVisible(), QStringLiteral("switch off: no section"));
        prefs->setViewCursorSection(true);
        // View cube clicks: Front face center → front view; near the top edge of Front → 45° between Front and Top.
        *center = viewport->camera().orbitCenter(); // the wheel zoom moved it
        viewport->turnView(0, -1, 0);
        waitFor([=] { return !viewport->turning(); }, 3000, QStringLiteral("turn to Front finished"));
    });
    steps->push_back([=] {
        c->expect(near(viewport->camera().forward(), {0, 1, 0}, 1e-3f), QStringLiteral("Front: looking along +Y"));
        auto* cube = window->findChild<QQuickItem*>(QStringLiteral("viewCube"));
        c->expect(cube && cube->isVisible(), QStringLiteral("view cube shown"));
        if (cube) {
            QVariant ok;
            const double s = cube->width() * 0.27;
            QMetaObject::invokeMethod(cube, "clickAt", Q_RETURN_ARG(QVariant, ok),
                                      Q_ARG(QVariant, cube->width() / 2),
                                      Q_ARG(QVariant, cube->height() / 2 - 0.8 * s));
            c->expect(ok.toBool(), QStringLiteral("click on the cube's Front face"));
        }
        waitFor([=] { return !viewport->turning(); }, 3000, QStringLiteral("edge turn finished"));
    });
    steps->push_back([=] {
        const float r = std::sqrt(0.5f);
        c->expect(near(viewport->camera().forward(), {0, r, -r}, 1e-3f),
                  QStringLiteral("edge click: between Front and Top"));
        c->expect(near(viewport->camera().orbitCenter(), *center, 1e-3f), QStringLiteral("orbit center kept"));
        c->expect(viewport->vertexUploads() == *uploads,
                  QStringLiteral("no vertex upload for clip, section and turns (%1 → %2)")
                      .arg(*uploads)
                      .arg(viewport->vertexUploads()));
        // A new file starts without a clip.
        scene->clear();
        scene->addFile(QUrl::fromLocalFile(model));
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model reloaded"));
    });
    steps->push_back([=] {
        c->expect(!viewport->clipActive(), QStringLiteral("clip reset for a new file"));
        viewport->setClipLayers(viewport->layerCount() / 4, viewport->layerCount() * 3 / 4);
        later(300);
    });
    (*next)();
}

void runPanelsSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                       SliceController* slicing, ResinController* resins, const QString& screenshot)
{
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    Preferences* prefs = Preferences::instance();
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-panels: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-panels:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(30, window, *poll);
            }
        };
        (*poll)();
    };
    auto findItem = std::make_shared<std::function<QQuickItem*(QQuickItem*, const QString&)>>();
    *findItem = [findItem](QQuickItem* item, const QString& name) -> QQuickItem* {
        if (item->objectName() == name) {
            return item;
        }
        for (QQuickItem* child : item->childItems()) {
            if (QQuickItem* found = (*findItem)(child, name)) {
                return found;
            }
        }
        return nullptr;
    };
    auto item = [=](const QString& name) { return (*findItem)(window->contentItem(), name); };
    auto key = [=](Qt::Key k, Qt::KeyboardModifiers mods, const QString& text) {
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyPress, k, mods, text);
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyRelease, k, mods, text);
    };
    auto clickItem = [=](QQuickItem* it) {
        const QPointF p = it->mapToScene(QPointF(it->width() / 2, it->height() / 2));
        QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, p, window->mapToGlobal(p), Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
        QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, p, window->mapToGlobal(p), Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
    };
    auto moveTo = [=](QPointF scenePos) {
        QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, scenePos, window->mapToGlobal(scenePos), Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
    };
    auto width0 = std::make_shared<double>(0);
    auto uploads = std::make_shared<quint64>(0);
    auto stepAtFit = std::make_shared<double>(0);

    steps->push_back([=] {
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model loaded"));
    });
    steps->push_back([=] {
        activateAndWait(window);
        c->expect(!prefs->leftPanelCollapsed() && !prefs->rightPanelCollapsed(), QStringLiteral("panels open at start"));
        auto* side = item(QStringLiteral("modePanelSide"));
        c->expect(side && side->x() < viewport->mapToScene({0, 0}).x(), QStringLiteral("mode panel on the left"));
        auto* common = item(QStringLiteral("scenePanelSide"));
        c->expect(common && common->mapToScene({0, 0}).x() > viewport->mapToScene({viewport->width(), 0}).x() - 1,
                  QStringLiteral("common panel on the right"));
        auto* cube = item(QStringLiteral("viewCube"));
        c->expect(cube && cube->mapToScene({0, 0}).x() > viewport->mapToScene({viewport->width() / 2, 0}).x(),
                  QStringLiteral("view cube on the right"));
        *width0 = viewport->width();
        *uploads = viewport->vertexUploads();
        key(Qt::Key_BracketLeft, Qt::ControlModifier, QStringLiteral("["));
        c->expect(prefs->leftPanelCollapsed(), QStringLiteral("Ctrl+[ collapses the mode panel"));
        later(500);
    });
    steps->push_back([=] {
        c->expect(viewport->width() > *width0 + 300,
                  QStringLiteral("viewport grows (%1 → %2)").arg(*width0).arg(viewport->width()));
        auto* tab = item(QStringLiteral("modePanelSideTab"));
        c->expect(tab && tab->isVisible(), QStringLiteral("left tab shown"));
        // The collapsed mode panel's shortcuts still work: H in the Hollow mode.
        window->setProperty("mode", QStringLiteral("hollow"));
        auto* hollow = HollowController::instance();
        const bool before = hollow && hollow->adding();
        key(Qt::Key_H, Qt::NoModifier, QStringLiteral("h"));
        c->expect(hollow && hollow->adding() != before, QStringLiteral("H works with the panel collapsed"));
        if (hollow) {
            hollow->setAdding(false);
        }
        window->setProperty("mode", QStringLiteral("transform"));
        c->expect(prefs->leftPanelCollapsed(), QStringLiteral("mode switches keep it collapsed"));
        if (tab) {
            clickItem(tab);
        }
        c->expect(!prefs->leftPanelCollapsed(), QStringLiteral("a click on the tab expands it"));
        key(Qt::Key_BracketRight, Qt::ControlModifier, QStringLiteral("]"));
        c->expect(prefs->rightPanelCollapsed(), QStringLiteral("Ctrl+] collapses the common panel"));
        later(500);
    });
    steps->push_back([=] {
        c->expect(viewport->width() > *width0 + 200,
                  QStringLiteral("viewport grows on the right (%1 → %2)").arg(*width0).arg(viewport->width()));
        prefs->sync();
        const auto stored = resintinker::settings::SettingsStore(prefs->fileName()).loadView();
        c->expect(stored.rightPanelCollapsed && !stored.leftPanelCollapsed, QStringLiteral("collapse state persisted"));
        key(Qt::Key_BracketRight, Qt::ControlModifier, QStringLiteral("]"));
        c->expect(!prefs->rightPanelCollapsed(), QStringLiteral("Ctrl+] expands again"));
        c->expect(viewport->vertexUploads() == *uploads,
                  QStringLiteral("no vertex upload for panel changes (%1 → %2)")
                      .arg(*uploads)
                      .arg(viewport->vertexUploads()));
#if !defined(NDEBUG) || defined(RESINTINKER_SANITIZERS_BUILD)
        resins->setField(QStringLiteral("layerHeightMm"), 0.2);
        resins->setField(QStringLiteral("antiAliasing"), 2);
#else
        (void)resins;
#endif
        window->setProperty("mode", QStringLiteral("slice"));
        slicing->slice();
        waitFor([=] { return !slicing->busy() && slicing->hasResult(); }, 80000, QStringLiteral("slicing finished"));
    });
    steps->push_back([=] {
        slicing->setPreviewActive(true);
        later(400);
    });
    // Rulers: scale from the sliced plate, readout at a known point, finer ticks when zoomed in.
    steps->push_back([=] {
        auto* preview = item(QStringLiteral("layerPreview"));
        auto* rulers = item(QStringLiteral("layerRulers"));
        c->expect(preview && rulers && rulers->isVisible(), QStringLiteral("rulers shown in the preview"));
        if (!preview || !rulers) {
            finish();
            return;
        }
        const double plateW = preview->property("plateWidthMm").toDouble();
        const auto plate = PrinterController::instance()->current().buildVolume();
        c->expect(std::abs(plateW - plate.width) < 0.01,
                  QStringLiteral("plate width of the result %1 = printer %2").arg(plateW).arg(plate.width));
        const QRectF img = preview->property("imageRect").toRectF();
        // A point 30 mm right of and 20 mm above the front-left corner.
        const double scale = img.width() / plateW;
        const QPointF local(img.x() + 30 * scale, img.y() + img.height() - 20 * scale);
        moveTo(preview->mapToScene(local));
        QTimer::singleShot(100, window, [=] {
            const double x = rulers->property("cursorXmm").toDouble(), y = rulers->property("cursorYmm").toDouble();
            c->expect(std::abs(x - 30) < 0.2 && std::abs(y - 20) < 0.2,
                      QStringLiteral("cursor readout X %1 Y %2 (expected 30, 20)").arg(x).arg(y));
            *stepAtFit = rulers->property("step").toDouble();
            // Zoom in a lot with the wheel over the preview.
            for (int i = 0; i < 12; ++i) {
                QWheelEvent wheel(local, preview->mapToGlobal(local), QPoint(), QPoint(0, 120), Qt::NoButton,
                                  Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(preview, &wheel);
            }
            later(200);
        });
    });
    steps->push_back([=] {
        auto* rulers = item(QStringLiteral("layerRulers"));
        const double step = rulers->property("step").toDouble();
        qInfo("self-test-panels: ruler step at fit %.1f mm, zoomed %.1f mm", *stepAtFit, step);
        c->expect(step < *stepAtFit, QStringLiteral("finer ticks when zoomed in (%1 → %2)").arg(*stepAtFit).arg(step));
        const double x = rulers->property("cursorXmm").toDouble(), y = rulers->property("cursorYmm").toDouble();
        c->expect(std::abs(x - 30) < 0.2 && std::abs(y - 20) < 0.2,
                  QStringLiteral("zoom towards the cursor keeps the readout (X %1 Y %2)").arg(x).arg(y));
        later(200);
    });
    // Rulers in inches: steps from the inch list, the readout still right.
    steps->push_back([=] {
        Preferences::instance()->setLengthUnit(1);
        later(150);
    });
    steps->push_back([=] {
        auto* rulers = item(QStringLiteral("layerRulers"));
        const double step = rulers->property("step").toDouble();
        const std::vector<double> inch{0.01, 0.05, 0.1, 0.5, 1, 2, 5};
        c->expect(std::any_of(inch.begin(), inch.end(), [step](double s) { return std::abs(s - step) < 1e-9; }),
                  QStringLiteral("ruler step %1 in is an inch step").arg(step));
        const double x = rulers->property("cursorXmm").toDouble(), y = rulers->property("cursorYmm").toDouble();
        c->expect(std::abs(x - 30) < 0.2 && std::abs(y - 20) < 0.2,
                  QStringLiteral("readout unchanged in inches (X %1 Y %2 mm)").arg(x).arg(y));
        Preferences::instance()->revert();
        later(100);
    });
    // Help → About: version, Qt version and the third-party notices.
    steps->push_back([=] {
        QObject* about = window->findChild<QObject*>(QStringLiteral("aboutDialog"));
        c->expect(about != nullptr, QStringLiteral("About dialog exists"));
        if (about) {
            QMetaObject::invokeMethod(about, "open");
        }
        later(300);
    });
    steps->push_back([=] {
        QObject* about = window->findChild<QObject*>(QStringLiteral("aboutDialog"));
        auto* content = about ? about->property("contentItem").value<QQuickItem*>() : nullptr;
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* it, const QString& name) {
            if (!it) {
                return static_cast<QQuickItem*>(nullptr);
            }
            if (it->objectName() == name) {
                return it;
            }
            for (QQuickItem* child : it->childItems()) {
                if (QQuickItem* hit = find(child, name)) {
                    return hit;
                }
            }
            return static_cast<QQuickItem*>(nullptr);
        };
        auto* version = find(content, QStringLiteral("aboutVersion"));
        auto* notices = find(content, QStringLiteral("aboutNotices"));
        const QString text = version ? version->property("text").toString() : QString();
        c->expect(about && about->property("opened").toBool(), QStringLiteral("About opens"));
        c->expect(text == QStringLiteral("ResinTinker ") + QCoreApplication::applicationVersion(),
                  QStringLiteral("About shows the version (%1)").arg(text));
        const QString n = notices ? notices->property("text").toString() : QString();
        c->expect(n.contains(QStringLiteral("LGPL")) && n.contains(QStringLiteral("miniz")),
                  QStringLiteral("About shows the third-party notices"));
        if (about) {
            QMetaObject::invokeMethod(about, "close");
        }
        later(100);
    });
    (*next)();
}

void runAutoSliceSelfTest(QQuickWindow* window, SceneController* scene, ResinController* resins,
                          SliceController* slicing, const QString& screenshot)
{
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-auto-slice: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-auto-slice:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(20, window, *poll);
            }
        };
        (*poll)();
    };
    auto key = [=](Qt::Key k, const QString& text) {
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyPress, k, Qt::NoModifier, text);
        QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, QEvent::KeyRelease, k, Qt::NoModifier, text);
    };
    auto current = [=] { return slicing->resultMatches(slicing->fingerprint()) && !slicing->busy(); };
    auto jobs = std::make_shared<int>(0);
    auto reused = std::make_shared<int>(0);
    IslandController* islands = IslandController::instance();
#if !defined(NDEBUG) || defined(RESINTINKER_SANITIZERS_BUILD)
    const double h1 = 0.2, h2 = 0.25, h3 = 0.3; // debug builds: coarse layers (same code paths)
#else
    const double h1 = 0.05, h2 = 0.1, h3 = 0.08;
#endif

    steps->push_back([=] {
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model loaded"));
    });
    // Entering the Slice mode slices once, without a click.
    steps->push_back([=] {
        activateAndWait(window);
        resins->setField(QStringLiteral("layerHeightMm"), h1);
#if !defined(NDEBUG) || defined(RESINTINKER_SANITIZERS_BUILD)
        resins->setField(QStringLiteral("antiAliasing"), 2);
#endif
        c->expect(!slicing->hasResult() && slicing->jobsStarted() == 0, QStringLiteral("nothing sliced outside the mode"));
        window->setProperty("mode", QStringLiteral("slice"));
        waitFor(current, 80000, QStringLiteral("slice on entering the mode"));
    });
    // Typing in a field does not slice; Enter commits and slices once.
    steps->push_back([=] {
        c->expect(slicing->jobsStarted() == 1, QStringLiteral("one slice on entering (%1)").arg(slicing->jobsStarted()));
        *jobs = slicing->jobsStarted();
        auto* field = window->findChild<QQuickItem*>(QStringLiteral("param_layerHeightMm"));
        c->expect(field != nullptr, QStringLiteral("layer height field"));
        if (field) {
            field->forceActiveFocus();
            QMetaObject::invokeMethod(field, "selectAll");
            for (const QChar ch : QString::number(h2)) {
                key(ch == u'.' ? Qt::Key_Period : Qt::Key(Qt::Key_0 + ch.digitValue()), QString(ch));
            }
        }
        later(800);
    });
    steps->push_back([=] {
        c->expect(slicing->jobsStarted() == *jobs && !slicing->busy(), QStringLiteral("typing does not slice"));
        key(Qt::Key_Return, QStringLiteral("\r"));
        c->expect(std::abs(resins->effective().layerHeightMm - h2) < 1e-9,
                  QStringLiteral("Enter commits the layer height (%1)").arg(resins->effective().layerHeightMm));
        waitFor([=] { return slicing->jobsStarted() > *jobs && current(); }, 80000,
                QStringLiteral("re-slice after Enter"));
    });
    // Debounce: two quick changes slice once.
    steps->push_back([=] {
        c->expect(slicing->jobsStarted() == *jobs + 1 && std::abs(slicing->result()->layerHeightMm - h2) < 1e-9,
                  QStringLiteral("one re-slice with the new layer height"));
        *jobs = slicing->jobsStarted();
        resins->setField(QStringLiteral("layerHeightMm"), h1);
        resins->setField(QStringLiteral("antiAliasing"), resins->effective().antiAliasing == 2 ? 4 : 2);
        waitFor([=] { return slicing->jobsStarted() > *jobs && current(); }, 80000,
                QStringLiteral("re-slice after two quick changes"));
    });
    steps->push_back([=] {
        later(600);
    });
    // Cancel holds automatic slicing until the next change; Export is disabled while slicing.
    steps->push_back([=] {
        c->expect(slicing->jobsStarted() == *jobs + 1,
                  QStringLiteral("two quick changes slice once (%1 jobs)").arg(slicing->jobsStarted() - *jobs));
        *jobs = slicing->jobsStarted();
        resins->setField(QStringLiteral("layerHeightMm"), h3);
        waitFor([=] { return slicing->busy(); }, 5000, QStringLiteral("automatic slice started"));
    });
    steps->push_back([=] {
        c->expect(!slicing->exportBlocker().isEmpty(), QStringLiteral("Export disabled while slicing"));
        slicing->cancel();
        c->expect(slicing->held(), QStringLiteral("cancel holds automatic slicing"));
        later(800);
    });
    steps->push_back([=] {
        c->expect(slicing->jobsStarted() == *jobs + 1 && !slicing->busy(), QStringLiteral("no restart after the cancel"));
        auto* notSliced = window->findChild<QQuickItem*>(QStringLiteral("notSliced"));
        auto* button = window->findChild<QQuickItem*>(QStringLiteral("sliceButton"));
        c->expect(notSliced && notSliced->isVisible() && button && button->isVisible() &&
                      button->property("text").toString() == QStringLiteral("Slice"),
                  QStringLiteral("\"Not sliced\" with a Slice button"));
        resins->setField(QStringLiteral("layerHeightMm"), h2); // the next change resumes it
        waitFor([=] { return !slicing->held() && current(); }, 80000, QStringLiteral("a change resumes slicing"));
    });
    // Slice → island check: the check reuses the current slice.
    steps->push_back([=] {
        *reused = islands ? islands->slicesReused() : 0;
        window->setProperty("mode", QStringLiteral("supports"));
        waitFor([=] { return islands && islands->checked() && !islands->checking(); }, 80000,
                QStringLiteral("island check finished"));
    });
    // Island check → Slice: a change in Supports, the check slices; Slice shows that result without a job.
    steps->push_back([=] {
        c->expect(islands && islands->slicesReused() == *reused + 1, QStringLiteral("island check reused the slice"));
        resins->setField(QStringLiteral("layerHeightMm"), h1);
        waitFor([=] { return islands && !islands->checking() && islands->checked(); }, 80000,
                QStringLiteral("island check after the change"));
    });
    steps->push_back([=] {
        *jobs = slicing->jobsStarted();
        window->setProperty("mode", QStringLiteral("slice"));
        c->expect(current(), QStringLiteral("Slice shows the island check's result at once"));
        later(700);
    });
    steps->push_back([=] {
        c->expect(slicing->jobsStarted() == *jobs, QStringLiteral("no slicing on entering with a shared result"));
        slicing->setPreviewActive(true);
        later(300);
    });
    // Performance overlay: last slice, memory and CPU (GPU only where the API reports timestamps).
    steps->push_back([=] {
        slicing->setPreviewActive(false);
        if (auto* action = window->findChild<QObject*>(QStringLiteral("overlayAction"))) {
            action->setProperty("checked", true);
        }
        later(1500);
    });
    steps->push_back([=] {
        auto* overlay = window->findChild<QQuickItem*>(QStringLiteral("perfOverlay"));
        const QString text = overlay ? overlay->property("text").toString() : QString();
        const QString layers = QStringLiteral("%1 layers").arg(slicing->layerCount());
        c->expect(overlay && overlay->isVisible(), QStringLiteral("overlay shown"));
        c->expect(text.contains(QStringLiteral("Last slice: ")) && text.contains(layers),
                  QStringLiteral("overlay shows the last slice (%1)").arg(text.section(u'\n', 7, 7)));
        static const QRegularExpression memory(QStringLiteral("Memory: +([0-9]+) MB"));
        const auto m = memory.match(text);
        c->expect(m.hasMatch() && m.captured(1).toInt() > 10, QStringLiteral("overlay shows the memory"));
        c->expect(text.contains(QStringLiteral(" cores · ")), QStringLiteral("overlay shows the CPU"));
        qInfo("self-test-auto-slice: overlay GPU line: %s", qPrintable(text.section(u'\n', 3, 3)));
        if (auto* action = window->findChild<QObject*>(QStringLiteral("overlayAction"))) {
            action->setProperty("checked", false);
        }
        later(100);
    });
    // Step arrows: one click on ▲ steps the field once.
    steps->push_back([=] {
        *jobs = 0;
        auto* field = window->findChild<QQuickItem*>(QStringLiteral("param_normalExposureS"));
        QQuickItem* up = nullptr;
        std::function<void(QQuickItem*)> find = [&](QQuickItem* it) { // Repeater delegates: visual children
            for (QQuickItem* child : it->childItems()) {
                if (child->objectName() == QStringLiteral("stepUp")) {
                    up = child;
                }
                find(child);
            }
        };
        if (field) {
            find(field);
        }
        c->expect(up && up->isVisible(), QStringLiteral("step arrow on the exposure field"));
        if (up) {
            scrollIntoView(field);
            const double before = resins->effective().normalExposureS;
            const double step = field->property("step").toDouble();
            const QPointF p = up->mapToScene(QPointF(up->width() / 2, up->height() / 2));
            QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
                window, p, window->mapToGlobal(p), Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
            QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
                window, p, window->mapToGlobal(p), Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
            const double after = resins->effective().normalExposureS;
            c->expect(std::abs(after - before - step) < 1e-9,
                      QStringLiteral("▲ steps the exposure once (%1 → %2, step %3)").arg(before).arg(after).arg(step));
        }
        later(100);
    });
    // Size compensation: an XY compensation edit re-slices and widens the layers by the distance.
    auto minX = std::make_shared<int>(0);
    steps->push_back([=] {
        const auto r = slicing->result();
        const std::size_t mid = r ? r->layers.size() / 2 : 0;
        *minX = r ? r->layers[mid].minX() : 0;
        *jobs = slicing->jobsStarted();
        resins->setField(QStringLiteral("xyCompensationMm"), 0.1);
        waitFor([=] { return slicing->jobsStarted() > *jobs && current(); }, 80000,
                QStringLiteral("re-slice after the XY compensation edit"));
    });
    steps->push_back([=] {
        const auto r = slicing->result();
        const int now = r->layers[r->layers.size() / 2].minX();
        const double expectPx = 0.1 / r->pixelWidthMm;
        c->expect(std::abs((*minX - now) - expectPx) <= 1.0,
                  QStringLiteral("XY compensation widens the layer by %1 px (%2 → %3)").arg(expectPx).arg(*minX).arg(now));
        resins->setField(QStringLiteral("xyCompensationMm"), 0.0);
        later(100);
    });
    (*next)();
}

void runExportChecksSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                             SliceController* slicing, const QString& screenshot)
{
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-export-checks: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-export-checks:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(20, window, *poll);
            }
        };
        (*poll)();
    };
    auto click = [=](QQuickItem* item) {
        scrollIntoView(item);
        const QPointF p = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
        QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, p, window->mapToGlobal(p), Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
        QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, p, window->mapToGlobal(p), Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
    };
    // Repeater delegates and popup contents have no QObject parent in the window: search the item tree.
    auto item = [=](const QString& name) -> QQuickItem* {
        std::function<QQuickItem*(QQuickItem*)> find = [&](QQuickItem* it) -> QQuickItem* {
            if (it->objectName() == name) {
                return it;
            }
            for (QQuickItem* child : it->childItems()) {
                if (QQuickItem* hit = find(child)) {
                    return hit;
                }
            }
            return nullptr;
        };
        return find(window->contentItem()->parentItem() ? window->contentItem()->parentItem() : window->contentItem());
    };
    // Checked: a current result with its islands.
    auto ready = [=] {
        return slicing->resultMatches(slicing->fingerprint()) && !slicing->busy() && slicing->islandMinPixels() >= 0;
    };
    auto check = [=](const QString& id) {
        for (const QVariant& v : slicing->checks()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("id")).toString() == id) {
                return m;
            }
        }
        return QVariantMap{};
    };
    auto jobs = std::make_shared<int>(0);
    auto islandAt = std::make_shared<QVector3D>();
    TransformController* transform = TransformController::instance();
    IslandController* islands = IslandController::instance();
    Preferences* prefs = Preferences::instance();

    steps->push_back([=] {
        waitFor([=] { return scene->scene().objects().size() == 1; }, 20000, QStringLiteral("model loaded"));
    });
    // A model on the plate: every check is clean, Export opens the save dialog at once.
    steps->push_back([=] {
        scene->selectObject(scene->scene().objects().front().id, Qt::NoModifier);
        window->setProperty("mode", QStringLiteral("slice"));
        waitFor(ready, 60000, QStringLiteral("sliced on entering the Slice mode"));
    });
    steps->push_back([=] {
        const QVariantList all = slicing->checks();
        c->expect(all.size() == 5, QStringLiteral("five checks (%1)").arg(all.size()));
        for (const QVariant& v : all) {
            const QVariantMap m = v.toMap();
            c->expect(m.value(QStringLiteral("ok")).toBool(),
                      QStringLiteral("clean: %1 (%2)")
                          .arg(m.value(QStringLiteral("id")).toString(), m.value(QStringLiteral("text")).toString()));
        }
        c->expect(slicing->exportWarnings().isEmpty(), QStringLiteral("no export warnings"));
        c->expect(item(QStringLiteral("check_islands")) != nullptr, QStringLiteral("checks shown in the panel"));
        auto* button = item(QStringLiteral("exportButton"));
        if (button) {
            click(button);
        }
        later(200);
    });
    steps->push_back([=] {
        QObject* confirm = window->findChild<QObject*>(QStringLiteral("exportConfirm"));
        QObject* files = window->findChild<QObject*>(QStringLiteral("exportFileDialog"));
        c->expect(confirm && !confirm->property("opened").toBool(), QStringLiteral("no confirmation without warnings"));
        c->expect(files && files->property("visible").toBool(), QStringLiteral("save dialog opened at once"));
        if (files) {
            QMetaObject::invokeMethod(files, "reject");
        }
        // Lift the model: its first layer starts in the air.
        transform->setKeepOnPlate(false);
        transform->setPosition(2, 5.0);
        waitFor([=] { return ready() && check(QStringLiteral("islands")).value(QStringLiteral("count")).toInt() > 0; },
                60000, QStringLiteral("lifted model re-sliced with an island"));
    });
    steps->push_back([=] {
        const QVariantMap m = check(QStringLiteral("islands"));
        c->expect(!m.value(QStringLiteral("ok")).toBool() && m.value(QStringLiteral("confirm")).toBool(),
                  QStringLiteral("islands warn: %1").arg(m.value(QStringLiteral("text")).toString()));
        const QStringList warnings = slicing->exportWarnings();
        c->expect(warnings.size() == 1 && warnings.front().contains(QStringLiteral("island")),
                  QStringLiteral("export warnings: %1").arg(warnings.join(QStringLiteral("; "))));
        const auto& found = slicing->islands();
        if (!found.empty()) {
            *islandAt = QVector3D(float(found.front().center.x), float(found.front().center.y),
                                  float(found.front().center.z));
        }
        // Export: the confirmation lists the island; Cancel writes nothing.
        if (auto* button = item(QStringLiteral("exportButton"))) {
            click(button);
        }
        later(200);
    });
    steps->push_back([=] {
        QObject* confirm = window->findChild<QObject*>(QStringLiteral("exportConfirm"));
        QObject* files = window->findChild<QObject*>(QStringLiteral("exportFileDialog"));
        c->expect(confirm && confirm->property("opened").toBool(), QStringLiteral("confirmation before export"));
        c->expect(files && !files->property("visible").toBool(), QStringLiteral("no save dialog before confirming"));
        if (auto* cancel = item(QStringLiteral("exportConfirmCancel"))) {
            click(cancel);
        }
        later(300);
    });
    steps->push_back([=] {
        QObject* confirm = window->findChild<QObject*>(QStringLiteral("exportConfirm"));
        QObject* files = window->findChild<QObject*>(QStringLiteral("exportFileDialog"));
        c->expect(confirm && !confirm->property("opened").toBool(), QStringLiteral("Cancel closes the confirmation"));
        c->expect(files && !files->property("visible").toBool(), QStringLiteral("Cancel opens no save dialog"));
        c->expect(slicing->exportMessage().isEmpty(), QStringLiteral("nothing written after Cancel"));
        if (auto* button = item(QStringLiteral("exportButton"))) {
            click(button);
        }
        later(300);
    });
    steps->push_back([=] {
        if (auto* anyway = item(QStringLiteral("exportAnyway"))) {
            click(anyway);
        }
        later(300);
    });
    steps->push_back([=] {
        QObject* files = window->findChild<QObject*>(QStringLiteral("exportFileDialog"));
        c->expect(files && files->property("visible").toBool(), QStringLiteral("Export anyway opens the save dialog"));
        if (files) {
            QMetaObject::invokeMethod(files, "reject");
        }
        // The minimum island size: detection again on the kept slice, no new slice.
        *jobs = slicing->jobsStarted();
        prefs->setViewIslandMinPixels(100);
        waitFor([=] { return slicing->islandMinPixels() == 100; }, 20000,
                QStringLiteral("islands re-detected with the new minimum size"));
    });
    steps->push_back([=] {
        c->expect(slicing->jobsStarted() == *jobs, QStringLiteral("minimum size change does not slice again"));
        prefs->setViewIslandMinPixels(2);
        waitFor([=] { return slicing->islandMinPixels() == 2; }, 20000, QStringLiteral("minimum size restored"));
    });
    // A click on the islands warning: Supports mode, the lowest island framed, islands shown at once.
    steps->push_back([=] {
        *jobs = slicing->jobsStarted();
        auto* warn = item(QStringLiteral("check_islands"));
        c->expect(warn && warn->isEnabled(), QStringLiteral("islands warning clickable"));
        if (warn) {
            click(warn);
        }
        later(300);
    });
    steps->push_back([=] {
        c->expect(window->property("mode").toString() == QStringLiteral("supports"),
                  QStringLiteral("switched to Supports (%1)").arg(window->property("mode").toString()));
        const auto t = viewport->camera().target();
        const QVector3D target(float(t.x), float(t.y), float(t.z));
        c->expect((target - *islandAt).length() < 0.5f,
                  QStringLiteral("island framed (target %1 %2 %3)").arg(t.x).arg(t.y).arg(t.z));
        c->expect(islands->checked() && islands->count() == int(slicing->islands().size()),
                  QStringLiteral("islands shown at once in Supports (%1)").arg(islands->count()));
        c->expect(slicing->jobsStarted() == *jobs, QStringLiteral("no slice for the Supports mode"));
        // Back on the plate, then beyond the right edge: the volume check.
        transform->setKeepOnPlate(true);
        const auto plate = PrinterController::instance()->current().buildVolume();
        transform->setPosition(0, plate.width / 2);
        window->setProperty("mode", QStringLiteral("slice"));
        waitFor([=] { return ready() && check(QStringLiteral("volume")).value(QStringLiteral("count")).toInt() == 1; },
                60000, QStringLiteral("model beyond the edge re-sliced with a volume warning"));
    });
    steps->push_back([=] {
        c->expect(check(QStringLiteral("islands")).value(QStringLiteral("ok")).toBool(),
                  QStringLiteral("no islands with the model on the plate"));
        scene->clearSelection();
        auto* warn = item(QStringLiteral("check_volume"));
        c->expect(warn && warn->isEnabled(), QStringLiteral("volume warning clickable"));
        if (warn) {
            click(warn);
        }
        later(300);
    });
    steps->push_back([=] {
        c->expect(window->property("mode").toString() == QStringLiteral("transform"),
                  QStringLiteral("switched to Transform (%1)").arg(window->property("mode").toString()));
        const auto& sel = scene->scene().selection();
        c->expect(sel.size() == 1 && sel.front() == scene->scene().objects().front().id,
                  QStringLiteral("the model outside is selected"));
        later(100);
    });
    (*next)();
}

void runHomeSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene, ProjectController* project,
                     HomeController* home, const QString& screenshot)
{
    Sequence seq;
    auto c = seq.c;
    auto steps = seq.steps;
    auto next = seq.next;
    const QString dir = QFileInfo(screenshot).absolutePath();
    const QString sphere = dir + QStringLiteral("/sphere.stl");
    const QString handle = dir + QStringLiteral("/handle.stl");
    const QString projectFile = dir + QStringLiteral("/home-test.rtproj");
    home->setCacheDir(dir + QStringLiteral("/home-cache"));
    auto finish = [=] {
        const bool saved = window->grabWindow().save(screenshot);
        c->expect(saved, QStringLiteral("screenshot saved"));
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-home: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
        for (const QString& f : c->failures) {
            qWarning("self-test-home:   %s", qPrintable(f));
        }
        QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
    };
    *next = [=] {
        if (steps->empty()) {
            finish();
            return;
        }
        auto step = steps->front();
        steps->erase(steps->begin());
        step();
    };
    auto later = [=](int ms) { QTimer::singleShot(ms, window, [next] { (*next)(); }); };
    auto waitFor = [=](std::function<bool()> cond, int timeoutMs, QString what) {
        auto timer = std::make_shared<QElapsedTimer>();
        timer->start();
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            if (cond()) {
                (*next)();
            } else if (timer->elapsed() > waitMs(timeoutMs)) {
                c->expect(false, what);
                finish();
            } else {
                QTimer::singleShot(30, window, *poll);
            }
        };
        (*poll)();
    };
    auto homeVisible = [=] { return window->property("homeVisible").toBool(); };
    auto card = [=](bool projects, int i) {
        const QVariantList list = projects ? home->projects() : home->models();
        return i < list.size() ? list[i].toMap() : QVariantMap{};
    };
    auto openFiles = [=](const QStringList& paths) {
        QVariantList urls;
        for (const QString& p : paths) {
            urls.append(QUrl::fromLocalFile(p));
        }
        QMetaObject::invokeMethod(window, "openFiles", Q_ARG(QVariant, QVariant(urls)));
    };
    auto moveTo = [=](QPointF scenePos) {
        QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, scenePos, window->mapToGlobal(scenePos), Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
    };
    auto click = [=](QPointF p) {
        QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, p, window->mapToGlobal(p), Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
        QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(
            window, p, window->mapToGlobal(p), Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
    };
    // Center of a column's card for `path` (the first card when empty), in scene coordinates.
    auto cardCenter = [=](const QString& gridName, const QString& path) {
        QQuickItem* grid = findItem(window->contentItem(), gridName);
        QQuickItem* content = grid ? grid->property("contentItem").value<QQuickItem*>() : nullptr;
        QQuickItem* best = nullptr;
        if (content) {
            for (QQuickItem* child : content->childItems()) {
                const QVariantMap info = child->property("info").toMap();
                if (!child->isVisible() || info.isEmpty()) {
                    continue;
                }
                if (!path.isEmpty() ? info.value("path").toString() == path
                                    : (!best || child->y() < best->y() || (child->y() == best->y() && child->x() < best->x()))) {
                    best = child;
                }
            }
        }
        return best ? best->mapToScene(QPointF(best->width() / 2, best->height() / 3)) : QPointF(-1, -1);
    };
    auto uploads = std::make_shared<quint64>(0);

    // Start without a file: Home, empty lists, no mode highlighted.
    steps->push_back([=] {
        c->expect(homeVisible(), QStringLiteral("Home shown on start without a file"));
        c->expect(home->projects().isEmpty() && home->models().isEmpty(), QStringLiteral("empty lists at first"));
        QQuickItem* transformButton = findItem(window->contentItem(), QStringLiteral("mode_transform"));
        c->expect(transformButton && !transformButton->property("checked").toBool(),
                  QStringLiteral("no mode highlighted on Home"));
        later(50);
    });
    // Opening files leaves Home and records them, most recent first.
    steps->push_back([=] {
        openFiles({sphere});
        c->expect(!homeVisible() && window->property("mode").toString() == QStringLiteral("transform"),
                  QStringLiteral("Open leaves Home for Transform"));
        waitFor([=] { return scene->count() == 1; }, 20000, QStringLiteral("sphere loaded"));
    });
    steps->push_back([=] {
        openFiles({handle});
        waitFor([=] { return scene->count() == 2; }, 20000, QStringLiteral("handle sphere loaded"));
    });
    steps->push_back([=] {
        c->expect(home->models().size() == 2 && card(false, 0).value("path").toString() == QFileInfo(handle).absoluteFilePath() &&
                      card(false, 1).value("path").toString() == QFileInfo(sphere).absoluteFilePath(),
                  QStringLiteral("models most recent first"));
        waitFor([=] { return home->pending() == 0 && !card(false, 0).value("preview").toString().isEmpty() &&
                             !card(false, 1).value("preview").toString().isEmpty(); },
                20000, QStringLiteral("model previews rendered"));
    });
    steps->push_back([=] {
        const QVariantMap m = card(false, 1);
        c->expect(m.value("triangles").toLongLong() >= 50000 && m.value("sizeX").toDouble() > 1 &&
                      !m.value("size").toString().isEmpty() && !m.value("used").toString().isEmpty(),
                  QStringLiteral("model details: %1 triangles, %2 mm").arg(m.value("triangles").toLongLong()).arg(m.value("sizeX").toDouble()));
        // Save a project: it gets a preview and a summary.
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = QObject::connect(project, &ProjectController::saved, window, [=](bool ok, const QString&) {
            QObject::disconnect(*conn);
            c->expect(ok, QStringLiteral("project saved"));
            waitFor([=] { return home->pending() == 0 && !card(true, 0).value("preview").toString().isEmpty(); },
                    20000, QStringLiteral("project card with the stored preview"));
        });
        project->saveAs(QUrl::fromLocalFile(projectFile));
    });
    steps->push_back([=] {
        const QVariantMap p = card(true, 0);
        c->expect(p.value("path").toString() == QFileInfo(projectFile).absoluteFilePath() &&
                      p.value("models").toInt() == 2 && !p.value("printer").toString().isEmpty() &&
                      !p.value("resin").toString().isEmpty() && p.value("missingModels").toInt() == 0,
                  QStringLiteral("project details: %1 models, printer '%2'").arg(p.value("models").toInt()).arg(p.value("printer").toString()));
        // Home over the plate and back: nothing uploaded again.
        *uploads = viewport->vertexUploads();
        window->setProperty("homeVisible", true);
        later(150);
    });
    steps->push_back([=] {
        QQuickItem* back = findItem(window->contentItem(), QStringLiteral("homeBack"));
        c->expect(back && back->isVisible(), QStringLiteral("Back to the plate offered with models on the plate"));
        // Hover the first model card: details appear over it.
        const QPointF p = cardCenter(QStringLiteral("homeModels"), {});
        c->expect(p.x() >= 0, QStringLiteral("model card found"));
        moveTo(p);
        later(100);
    });
    steps->push_back([=] {
        QQuickItem* grid = findItem(window->contentItem(), QStringLiteral("homeModels"));
        QQuickItem* details = findItem(grid, QStringLiteral("cardDetails"));
        bool anyVisible = false;
        if (grid) {
            std::function<void(QQuickItem*)> scan = [&](QQuickItem* it) {
                if (it->objectName() == QStringLiteral("cardDetails") && it->isVisible()) {
                    anyVisible = true;
                }
                for (QQuickItem* ch : it->childItems()) {
                    scan(ch);
                }
            };
            scan(grid);
        }
        c->expect(details && anyVisible, QStringLiteral("details shown on hover"));
        QMetaObject::invokeMethod(findItem(window->contentItem(), QStringLiteral("homeScreen")), "backRequested");
        later(150);
    });
    steps->push_back([=] {
        c->expect(!homeVisible(), QStringLiteral("Back to the plate leaves Home"));
        c->expect(viewport->vertexUploads() == *uploads,
                  QStringLiteral("no vertex upload after Home (%1 → %2)").arg(*uploads).arg(viewport->vertexUploads()));
        // Clicking the sphere's model card adds it and opens Transform; it moves to the first place.
        window->setProperty("homeVisible", true);
        later(150);
    });
    steps->push_back([=] {
        const QPointF p = cardCenter(QStringLiteral("homeModels"), QFileInfo(sphere).absoluteFilePath());
        c->expect(p.x() >= 0, QStringLiteral("sphere card found"));
        click(p);
        waitFor([=] { return scene->count() == 3; }, 20000, QStringLiteral("model card adds the model"));
    });
    steps->push_back([=] {
        c->expect(!homeVisible() && window->property("mode").toString() == QStringLiteral("transform"),
                  QStringLiteral("model card opens Transform"));
        c->expect(card(false, 0).value("path").toString() == QFileInfo(sphere).absoluteFilePath(),
                  QStringLiteral("clicked model moves to the first place"));
        // A file gone from disk: greyed, then removed from the list (the file is not touched by the list).
        QFile::rename(handle, handle + QStringLiteral(".gone"));
        home->refresh();
        const QVariantMap gone = card(false, 1);
        c->expect(gone.value("path").toString() == QFileInfo(handle).absoluteFilePath() && !gone.value("exists").toBool(),
                  QStringLiteral("missing file marked"));
        home->removeModel(QFileInfo(handle).absoluteFilePath());
        c->expect(home->models().size() == 1, QStringLiteral("Remove from list"));
        QFile::rename(handle + QStringLiteral(".gone"), handle);
        // Cached previews are shown at once.
        home->refresh();
        c->expect(home->pending() == 0 && !card(false, 0).value("preview").toString().isEmpty(),
                  QStringLiteral("preview from the cache without a new job"));
        window->setProperty("homeVisible", true);
        later(300);
    });
    (*next)();
}
