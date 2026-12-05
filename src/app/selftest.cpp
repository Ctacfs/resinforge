#include "selftest.h"

#include "transformcontroller.h"
#include "viewportitem.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QQuickWindow>
#include <QStringList>
#include <QTimer>
#include <QWheelEvent>

#include <cmath>
#include <memory>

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
        c->near(t->worldBounds().min.z, before.min.z, QStringLiteral("model did not move on Apply (min Z)"));
        c->near(t->worldBounds().max.y, before.max.y, QStringLiteral("model did not move on Apply (max Y)"));

        t->undo();
        c->near(t->rotX(), 90, QStringLiteral("rotX after undo of Apply"));
        c->near(t->scaleX(), 120, QStringLiteral("scaleX after undo of Apply"));
        t->redo();
        c->expect(!t->canApply(), QStringLiteral("nothing to apply after redo of Apply"));

        c->expect(!t->outOfVolume(), QStringLiteral("model inside the volume before moving it out: %1, size %2 x %3 x %4")
                                         .arg(t->volumeWarning()).arg(t->sizeX()).arg(t->sizeY()).arg(t->sizeZ()));
        t->setPosition(0, 60); // partly beyond the +X edge, still in view
        c->expect(t->outOfVolume() && t->volumeWarning().contains(QStringLiteral("+X")),
                  QStringLiteral("out-of-volume warning names +X"));
        c->near(t->posX(), 60, QStringLiteral("posX near the edge"));

        // Screenshot with the red tint, then come back and zoom at the (moved, rotated) model.
        QTimer::singleShot(600, viewport, [=] {
            const bool saved = window->grabWindow().save(screenshot);
            c->expect(saved, QStringLiteral("screenshot saved"));
            t->undo();
            c->expect(!t->outOfVolume(), QStringLiteral("back inside after undo"));
            viewport->fitView();

            auto sources = std::make_shared<QStringList>();
            QObject::connect(viewport, &ViewportItem::pickApplied, viewport,
                             [sources](const QString& s) { sources->append(s); });
            QTimer::singleShot(400, viewport, [=] {
                const QPointF scenePos = viewport->mapToScene({viewport->width() / 2, viewport->height() / 2});
                QWheelEvent ev(scenePos, window->mapToGlobal(scenePos), QPoint(), QPoint(0, 120), Qt::NoButton,
                               Qt::NoModifier, Qt::NoScrollPhase, false);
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
                qInfo("self-test-transform: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(screenshot));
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
