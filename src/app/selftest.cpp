#include "selftest.h"

#include "scenecontroller.h"
#include "transformcontroller.h"
#include "viewportitem.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStringList>
#include <QTimer>
#include <QWheelEvent>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace {

struct Checker
{
    QStringList failures;
    void expect(bool ok, const QString& what)
    {
        if (!ok) {
            failures << what;
        }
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
            if (deadline->elapsed() > 30000) {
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
    using resinforge::core::ObjectId;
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
            } else if (deadline->elapsed() > 30000) {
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
        auto eyeBefore = std::make_shared<resinforge::core::Vec3>(viewport->camera().eye());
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
            c->expect(resinforge::core::length(cam.eye() - *eyeBefore) < 1e-2f,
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
            c->expect(pv->has_value() && resinforge::core::length(
                                             **pv - resinforge::core::Vec3{float(centerA.x), float(centerA.y),
                                                                           float(centerA.z)}) < 1e-3f,
                      QStringLiteral("right double-click: orbit center at the selected model's center"));
            c->expect(resinforge::core::length(viewport->camera().eye() - eye) < 1e-2f,
                      QStringLiteral("right double-click does not move the camera"));
            clickAt(window, viewport, {4, 4}); // background in the top-left corner
            later(800);
        });
    });
    steps->push_back([=] {
        // No selection: right double-click puts the orbit center on the plate center.
        doubleClickAt(window, viewport, {40, 40}, Qt::RightButton);
        const auto& pv = viewport->camera().pivot();
        c->expect(pv.has_value() && resinforge::core::length(*pv) < 1e-3f,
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
        c->expect(ms < 16.0, QStringLiteral("duplicate within one frame (%1 ms)").arg(ms));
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

void runGizmoSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene, TransformController* t,
                      const QString& screenshot)
{
    using namespace resinforge::core;
    auto c = std::make_shared<Checker>();
    auto steps = std::make_shared<std::vector<std::function<void()>>>();
    auto next = std::make_shared<std::function<void()>>();
    auto finish = [=] {
        const bool ok = c->failures.isEmpty();
        qInfo("self-test-gizmo: slowest drag update %.3f ms, slowest hover hit test %.3f ms, %lld triangles",
              viewport->gizmoMaxUpdateMs(), viewport->gizmoMaxHitMs(), static_cast<long long>(viewport->triangleCount()));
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
            } else if (deadline->elapsed() > 30000) {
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
    auto startWorld = std::make_shared<WorldTransform>();
    steps->push_back([=] {
        t->setGizmoMode(2);
        *start = t->placement();
        if (const auto* o = scene->scene().find(scene->singleSelection())) {
            *startWorld = scene->worldTransform(*o);
        }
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
            // The model point that was at the gizmo center stays there (in XY): it turned in place.
            if (const auto* o = scene->scene().find(scene->singleSelection()); o && startWorld->bounds.valid) {
                const Vec3d pivot = startWorld->bounds.center();
                const Vec3d local = startWorld->linear.inverse() * (pivot - startWorld->translation);
                const WorldTransform w = scene->worldTransform(*o);
                const Vec3d now = w.linear * local + w.translation;
                c->expect(std::hypot(now.x - pivot.x, now.y - pivot.y) < 0.05,
                          QStringLiteral("ring Z turns around a fixed point (moved %1 mm)")
                              .arg(std::hypot(now.x - pivot.x, now.y - pivot.y)));
            }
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
            if (hitTest(GizmoMode::Move, viewport->gizmoView(), viewport->gizmoCenter(), {float(p.x()), float(p.y())},
                        t->keepOnPlate()) == GizmoHandle::None) {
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
                          window->mapToGlobal(viewport->mapToScene(px(axisPoint({1, 0, 0}, 0.6f)))), QPointF());
        QCoreApplication::sendEvent(window, &hover);
        c->expect(viewport->vertexUploads() == *uploads, QStringLiteral("no vertex upload during drags"));
        QTimer::singleShot(300, viewport, [=] {
            c->expect(window->grabWindow().save(screenshot), QStringLiteral("screenshot saved"));
            (*next)();
        });
    });
    (*next)();
}
