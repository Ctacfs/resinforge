#include "hollowcontroller.h"
#include "homecontroller.h"
#include "islandcontroller.h"
#include "preferences.h"
#include "printercontroller.h"
#include "projectcontroller.h"
#include "resincontroller.h"
#include "resintinker/settings/legacy.hpp"
#include "resintinker/settings/settingsstore.hpp"
#include "scenecontroller.h"
#include "selftest.h"
#include "slicecontroller.h"
#include "supportcontroller.h"
#include "transformcontroller.h"
#include "viewportitem.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QIcon>
#include <QLoggingCategory>
#include <QPalette>
#include <QQmlApplicationEngine>
#include <QQuickGraphicsConfiguration>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QWheelEvent>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
QPalette darkPalette()
{
    QPalette p;
    const QColor window(0x26, 0x28, 0x2c), base(0x1e, 0x20, 0x23), text(0xdd, 0xdf, 0xe4);
    const QColor highlight(0x3d, 0x8b, 0xd9);
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, window);
    p.setColor(QPalette::ToolTipBase, base);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, window);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, QColor(0x80, 0x84, 0x8c));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x70, 0x74, 0x7a));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x70, 0x74, 0x7a));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x70, 0x74, 0x7a));
    return p;
}
} // namespace

int main(int argc, char* argv[])
{
    // --version before the application object: it needs no display (packaging checks, ssh, containers).
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") == 0 || std::strcmp(argv[i], "-v") == 0) {
            std::fputs("ResinTinker " RESINTINKER_VERSION "\n", stdout);
            std::fflush(stdout);
            return EXIT_SUCCESS;
        }
    }
    // QApplication (not QGuiApplication): desktop platform themes only provide their native file dialogs
    // (path entry, hidden files, bookmarks) to widget applications — KDE's dialog is widget-based.
    QApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("ResinTinker"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("ResinTinker"));
    QGuiApplication::setOrganizationName(QStringLiteral("ResinTinker"));
    QGuiApplication::setApplicationVersion(QStringLiteral(RESINTINKER_VERSION));
    // Wayland/X11 match windows to the desktop entry by this id (icon in the task bar and the dock).
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.deepfoundry.ResinTinker"));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/io.github.deepfoundry.ResinTinker-256.png")));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Slicer for MSLA resin 3D printers"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption grabOption(
        QStringLiteral("grab"),
        QStringLiteral("Development: save a screenshot of the window to <png> once the "
                       "model is shown, then quit."),
        QStringLiteral("png"));
    parser.addOption(grabOption);
    QCommandLineOption benchOption(
        QStringLiteral("bench-orbit"),
        QStringLiteral("Development: once the model is shown, orbit continuously for "
                       "<seconds>, print frame statistics and quit."),
        QStringLiteral("seconds"));
    parser.addOption(benchOption);
    QCommandLineOption zoomTestOption(
        QStringLiteral("self-test-zoom"),
        QStringLiteral("Development: once the model is shown, send wheel events over "
                       "the model and over empty space, log the picks and quit."));
    parser.addOption(zoomTestOption);
    QCommandLineOption prefsTestOption(
        QStringLiteral("self-test-preferences"),
        QStringLiteral("Development: open the Preferences window, apply one change "
                       "and revert another, save a screenshot to <png> and quit."),
        QStringLiteral("png"));
    parser.addOption(prefsTestOption);
    QCommandLineOption transformTestOption(
        QStringLiteral("self-test-transform"),
        QStringLiteral("Development: run scripted transforms on the model, check "
                       "them, save a screenshot, then quit."),
        QStringLiteral("png"));
    parser.addOption(transformTestOption);
    QCommandLineOption sceneTestOption(QStringLiteral("self-test-scene"),
                                       QStringLiteral("Development: multi-model checks on the given model "
                                                      "(adds it twice), save a screenshot, then quit."),
                                       QStringLiteral("png"));
    parser.addOption(sceneTestOption);
    QCommandLineOption gizmoTestOption(
        QStringLiteral("self-test-gizmo"),
        QStringLiteral("Development: scripted gizmo drags on the model, save a "
                       "screenshot, then quit."),
        QStringLiteral("png"));
    parser.addOption(gizmoTestOption);
    QCommandLineOption printersTestOption(
        QStringLiteral("self-test-printers"),
        QStringLiteral("Development: printer profile switching and manager "
                       "checks (use with --profiles-dir), screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(printersTestOption);
    QCommandLineOption resinsTestOption(
        QStringLiteral("self-test-resins"),
        QStringLiteral("Development: Slice panel / resin profile checks (use with "
                       "--profiles-dir), screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(resinsTestOption);
    QCommandLineOption sliceTestOption(
        QStringLiteral("self-test-slice"),
        QStringLiteral("Development: slice the loaded model, check layers, preview, "
                       "outdated state and cancel, screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(sliceTestOption);
    QCommandLineOption copiesOption(
        QStringLiteral("copies"),
        QStringLiteral("Development: duplicate the first loaded model to n copies "
                       "and arrange them."),
        QStringLiteral("n"));
    parser.addOption(copiesOption);
    QCommandLineOption configOption(
        QStringLiteral("config"),
        QStringLiteral("Read and write settings from <file> instead of the default "
                       "location."),
        QStringLiteral("file"));
    parser.addOption(configOption);
    QCommandLineOption profilesDirOption(
        QStringLiteral("profiles-dir"),
        QStringLiteral("Use <dir> for user printer profiles instead of the default "
                       "location."),
        QStringLiteral("dir"));
    parser.addOption(profilesDirOption);
    QCommandLineOption recoveryDirOption(
        QStringLiteral("recovery-dir"),
        QStringLiteral("Use <dir> for crash-recovery copies instead of the default "
                       "location."),
        QStringLiteral("dir"));
    parser.addOption(recoveryDirOption);
    QCommandLineOption projectTestOption(
        QStringLiteral("self-test-project"),
        QStringLiteral("Development: project save/open/bundle/missing model/profile "
                       "warning/recovery checks (use with --profiles-dir and "
                       "--recovery-dir), screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(projectTestOption);
    QCommandLineOption recoveryTestOption(
        QStringLiteral("self-test-recovery"),
        QStringLiteral("Development: the start after --self-test-project; checks "
                       "the restore offer, screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(recoveryTestOption);
    QCommandLineOption supportsTestOption(
        QStringLiteral("self-test-supports"),
        QStringLiteral("Development: scripted support placement, selection, "
                       "slicing and project round trip; screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(supportsTestOption);
    QCommandLineOption viewTestOption(
        QStringLiteral("self-test-view"),
        QStringLiteral("Development: View block (hide/fade categories, persistence, "
                       "clicks through hidden objects); screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(viewTestOption);
    QCommandLineOption viewportToolsTestOption(
        QStringLiteral("self-test-viewport-tools"),
        QStringLiteral("Development: layer range clip, section under the cursor, view cube; screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(viewportToolsTestOption);
    QCommandLineOption homeTestOption(
        QStringLiteral("self-test-home"),
        QStringLiteral("Development: Home screen (recent projects and models, previews, details); screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(homeTestOption);
    QCommandLineOption panelsTestOption(
        QStringLiteral("self-test-panels"),
        QStringLiteral("Development: collapsible side panels and layer preview rulers; screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(panelsTestOption);
    QCommandLineOption autoSliceTestOption(
        QStringLiteral("self-test-auto-slice"),
        QStringLiteral("Development: automatic slicing in the Slice mode and the result shared with the island "
                       "check; screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(autoSliceTestOption);
    QCommandLineOption exportChecksTestOption(
        QStringLiteral("self-test-export-checks"),
        QStringLiteral("Development: checks before export in the Slice mode (islands, volume, navigation, "
                       "confirmation); screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(exportChecksTestOption);
    QCommandLineOption supportEditingTestOption(
        QStringLiteral("self-test-support-editing"),
        QStringLiteral("Development: island check, tip drag, G move, apply to selected, "
                       "overhangs; screenshot, exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(supportEditingTestOption);
    QCommandLineOption treeSupportsTestOption(
        QStringLiteral("self-test-tree-supports"),
        QStringLiteral("Development: tree supports (E, drag by part, Free edit, active support); screenshot, "
                       "exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(treeSupportsTestOption);
    QCommandLineOption hollowTestOption(
        QStringLiteral("self-test-hollow"),
        QStringLiteral("Development: hollowing (holes, channels, trapped resin, slicing, project); screenshot, "
                       "exit 0/1."),
        QStringLiteral("png"));
    parser.addOption(hollowTestOption);
    parser.addPositionalArgument(QStringLiteral("file"),
                                 QStringLiteral("Model (STL) or project (.rtproj, .rfproj) to open."),
                                 QStringLiteral("[file]"));
    parser.process(app);

    QQuickStyle::setStyle(QStringLiteral("Fusion"));
    QGuiApplication::setPalette(darkPalette());
    qInfo("ResinTinker %s, Qt %s, platform: %s", RESINTINKER_VERSION, qVersion(),
          qPrintable(QGuiApplication::platformName()));

    // First start after the rename: copy ResinForge's settings, profiles and recovery copy (not in isolated runs).
    if (!parser.isSet(configOption) && !parser.isSet(profilesDirOption) && !parser.isSet(recoveryDirOption)) {
        resintinker::settings::migrateFromResinForge();
    }
    auto store = parser.isSet(configOption)
                     ? std::make_unique<resintinker::settings::SettingsStore>(parser.value(configOption))
                     : std::make_unique<resintinker::settings::SettingsStore>();
    qInfo("settings: %s", qPrintable(store->fileName()));
    Preferences preferences(std::move(store));
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &preferences, &Preferences::sync);
    using resintinker::settings::PrinterProfileStore;
    using resintinker::settings::ResinProfileStore;
    const QString profilesRoot = parser.value(profilesDirOption);
    PrinterController printers(parser.isSet(profilesDirOption)
                                   ? PrinterProfileStore::directoryIn(profilesRoot)
                                   : PrinterProfileStore::defaultDirectory(),
                               preferences.currentPrinter(),
                               [&preferences](const QString& id) { preferences.saveCurrentPrinter(id); });
    qInfo("printer profiles: %s; current: %s", qPrintable(printers.directory()),
          qPrintable(printers.currentName()));
    ResinController resins(parser.isSet(profilesDirOption) ? ResinProfileStore::directoryIn(profilesRoot)
                                                           : ResinProfileStore::defaultDirectory(),
                           &printers, &preferences);
    qInfo("resin: %s", qPrintable(resins.currentName()));
    SceneController scene(printers.current().buildVolume());
    QObject::connect(&printers, &PrinterController::printerChanged, &scene,
                     [&] { scene.setBuildVolume(printers.current().buildVolume()); });
    TransformController transform(&scene);
    using resintinker::settings::SupportProfileStore;
    SupportController supports(parser.isSet(profilesDirOption)
                                   ? SupportProfileStore::directoryIn(profilesRoot)
                                   : SupportProfileStore::defaultDirectory(),
                               &scene);
    SliceController slicing(&scene, &printers, &resins);
    IslandController islands(&slicing, &supports, &preferences);
    HollowController hollow(&scene, &supports, &preferences);
    const QString recoveryDir =
        parser.isSet(recoveryDirOption)
            ? parser.value(recoveryDirOption)
            : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/recovery");
    ProjectController project(&scene, &printers, &resins, recoveryDir);
    project.setSlicing(&slicing);
    HomeController home(&scene, &project);

    QQmlApplicationEngine engine;
    QUrl initialFile;
    if (!parser.positionalArguments().isEmpty()) {
        initialFile = QUrl::fromUserInput(parser.positionalArguments().constFirst(), QDir::currentPath(),
                                          QUrl::AssumeLocalFile);
    }
    // Help → About: version, Qt and the third-party notices (embedded from packaging/).
    QFile notices(QStringLiteral(":/about/THIRD-PARTY-NOTICES.txt"));
    const QString noticesText =
        notices.open(QIODevice::ReadOnly) ? QString::fromUtf8(notices.readAll()) : QString();
    const QVariantMap appInfo{{QStringLiteral("version"), QStringLiteral(RESINTINKER_VERSION)},
                              {QStringLiteral("qtVersion"), QString::fromLatin1(qVersion())},
                              {QStringLiteral("source"), QStringLiteral("https://github.com/DeepFoundry/ResinTinker")},
                              {QStringLiteral("notices"), noticesText}};
    // Home screen on start: without a file, outside automated runs (self-tests, grab, bench) unless the Home
    // self-test asks for it.
    bool automated = false;
    for (const QString& name : parser.optionNames()) {
        automated = automated || name.startsWith(QLatin1String("self-test")) || name == QLatin1String("grab") ||
                    name.startsWith(QLatin1String("bench"));
    }
    const bool showHome = (initialFile.isEmpty() && !automated) || parser.optionNames().contains(QStringLiteral("self-test-home"));
    engine.setInitialProperties({{QStringLiteral("initialFile"), initialFile},
                                 {QStringLiteral("showHomeOnStart"), showHome},
                                 {QStringLiteral("openPreferencesOnStart"), parser.isSet(prefsTestOption)},
                                 {QStringLiteral("appInfo"), appInfo}});
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(EXIT_FAILURE); }, Qt::QueuedConnection);
    engine.loadFromModule("ResinTinker", "Main");
    // GPU timestamps for the performance overlay (a few microseconds per frame); set before the scene graph starts,
    // which happens on the first expose in the event loop.
    if (!engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            QQuickGraphicsConfiguration config = window->graphicsConfiguration();
            config.setTimestamps(true);
            window->setGraphicsConfiguration(config);
        }
    }

    if (parser.isSet(grabOption) && !engine.rootObjects().isEmpty()) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        auto* viewport = window ? window->findChild<QObject*>(QStringLiteral("viewport")) : nullptr;
        const QString out = parser.value(grabOption);
        auto* poll = new QTimer(&app);
        auto* deadline = new QElapsedTimer;
        deadline->start();
        QObject::connect(poll, &QTimer::timeout, &app, [=] {
            // Successful loads report a load time; failed ones just stop loading (and show an error).
            const bool ready = viewport && !viewport->property("loading").toBool();
            if ((ready && deadline->elapsed() > 1500) || deadline->elapsed() > 20000) {
                poll->stop();
                const bool saved = window->grabWindow().save(out);
                qInfo("grab: %s %s", saved ? "saved" : "FAILED to save", qPrintable(out));
                QCoreApplication::exit(saved ? EXIT_SUCCESS : EXIT_FAILURE);
            }
        });
        poll->start(250);
    }
    if (parser.isSet(benchOption) && !engine.rootObjects().isEmpty()) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        auto* viewport = window ? window->findChild<ViewportItem*>(QStringLiteral("viewport")) : nullptr;
        const double seconds = parser.value(benchOption).toDouble();
        if (viewport) {
            QObject::connect(viewport, &ViewportItem::benchmarkFinished, &app,
                             [viewport](const QString& report) {
                                 qInfo("load time: %.0f ms", viewport->lastLoadMs());
                                 qInfo("%s", qPrintable(report));
                                 QCoreApplication::quit();
                             });
            auto* poll = new QTimer(&app);
            QObject::connect(poll, &QTimer::timeout, &app, [=] {
                if (!viewport->property("loading").toBool() &&
                    viewport->property("lastLoadMs").toDouble() > 0) {
                    poll->stop();
                    viewport->startOrbitBenchmark(seconds);
                }
            });
            poll->start(250);
        }
    }
    if (parser.isSet(zoomTestOption) && !engine.rootObjects().isEmpty()) {
        QLoggingCategory::setFilterRules(QStringLiteral("resintinker.viewport.debug=true"));
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        auto* viewport = window ? window->findChild<ViewportItem*>(QStringLiteral("viewport")) : nullptr;
        if (viewport) {
            auto wheelAt = [window, viewport](QPointF itemPos) {
                const QPointF scenePos = viewport->mapToScene(itemPos);
                QWheelEvent ev(scenePos, window->mapToGlobal(scenePos), QPoint(), QPoint(0, 120),
                               Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(window, &ev);
            };
            // Expectation: three wheel events -> three picks, and the first one (screen center, over
            // the freshly fitted model) hits the model. Anything else exits with code 1 (used by CI).
            auto sources = std::make_shared<QStringList>();
            QObject::connect(viewport, &ViewportItem::pickApplied, &app,
                             [sources](const QString& source) { sources->append(source); });
            // With "zoom to cursor" disabled in the settings, the wheel zooms to the view center: no picks.
            const bool zoomToCursor = preferences.mouse().zoomToCursor;
            qInfo("self-test-zoom: zoom to cursor %s", zoomToCursor ? "on" : "off");
            auto finish = [sources, zoomToCursor] {
                const bool ok = zoomToCursor
                                    ? sources->size() == 3 && sources->constFirst() == QLatin1String("model")
                                    : sources->isEmpty();
                qInfo("self-test-zoom: %s (picks: %s)", ok ? "PASS" : "FAIL",
                      qPrintable(sources->join(QStringLiteral(", "))));
                QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
            };
            auto* poll = new QTimer(&app);
            auto* deadline = new QElapsedTimer;
            deadline->start();
            QObject::connect(poll, &QTimer::timeout, &app, [=] {
                if (viewport->loading() || viewport->lastLoadMs() <= 0) {
                    if (deadline->elapsed() > 30000) {
                        poll->stop();
                        qWarning("self-test-zoom: FAIL (model was not shown within 30 s)");
                        QCoreApplication::exit(EXIT_FAILURE);
                    }
                    return;
                }
                poll->stop();
                const QPointF center(viewport->width() / 2, viewport->height() / 2);
                wheelAt(center);
                QTimer::singleShot(700, viewport,
                                   [=] { wheelAt({viewport->width() * 0.5, viewport->height() * 0.97}); });
                QTimer::singleShot(1400, viewport, [=] { wheelAt({viewport->width() * 0.5, 3.0}); });
                QTimer::singleShot(2500, viewport, finish);
            });
            poll->start(250);
        }
    }
    if (parser.isSet(prefsTestOption) && !engine.rootObjects().isEmpty()) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        const QString out = parser.value(prefsTestOption);
        QTimer::singleShot(1500, &app, [window, out, &preferences] {
            auto* prefsWindow = window->findChild<QQuickWindow*>(QStringLiteral("preferencesWindow"));
            if (!prefsWindow || !prefsWindow->isVisible()) {
                qWarning("self-test-preferences: FAIL (window not open)");
                QCoreApplication::exit(EXIT_FAILURE);
                return;
            }
            // Through the same property interface the QML controls use: one change is applied (saved),
            // a second one is reverted (Cancel) and must not reach the file.
            preferences.setProperty("mouseInvertWheel", true);
            preferences.setProperty("importDefaultUnit", 2); // inch
            preferences.setProperty("modelSpacing", 8.0);
            preferences.setProperty("navShowPivot", false);
            preferences.setProperty("navCloseRange", 30.0);
            const bool dirtyAfterEdit = preferences.dirty();
            QMetaObject::invokeMethod(&preferences, "apply");
            preferences.setProperty("mouseOrbitMiddle", true);
            preferences.setProperty("navDoubleClickPivot", false); // reverted below
            QTimer::singleShot(300, prefsWindow, [prefsWindow, out, &preferences, dirtyAfterEdit] {
                const bool saved = prefsWindow->grabWindow().save(out);
                QMetaObject::invokeMethod(&preferences, "revert");
                const bool ok = saved && dirtyAfterEdit && !preferences.dirty() &&
                                !preferences.mouseOrbitMiddle() && preferences.mouseInvertWheel() &&
                                preferences.importDefaultUnit() == 2 && preferences.modelSpacing() == 8.0 &&
                                !preferences.navShowPivot() && preferences.navDoubleClickPivot() &&
                                preferences.navCloseRange() == 30.0;
                qInfo("self-test-preferences: %s, screenshot %s", ok ? "PASS" : "FAIL", qPrintable(out));
                QCoreApplication::exit(ok ? EXIT_SUCCESS : EXIT_FAILURE);
            });
        });
    }
    if (parser.isSet(transformTestOption) && !engine.rootObjects().isEmpty()) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        auto* viewport = window ? window->findChild<ViewportItem*>(QStringLiteral("viewport")) : nullptr;
        if (viewport) {
            runTransformSelfTest(window, viewport, &transform, parser.value(transformTestOption));
        }
    }
    if (parser.isSet(sceneTestOption) && !engine.rootObjects().isEmpty()) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        auto* viewport = window ? window->findChild<ViewportItem*>(QStringLiteral("viewport")) : nullptr;
        if (viewport && !initialFile.isEmpty()) {
            runSceneSelfTest(window, viewport, &scene, &transform, initialFile,
                             parser.value(sceneTestOption));
        }
    }
    if (parser.isSet(gizmoTestOption) && !engine.rootObjects().isEmpty()) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        auto* viewport = window ? window->findChild<ViewportItem*>(QStringLiteral("viewport")) : nullptr;
        if (viewport) {
            runGizmoSelfTest(window, viewport, &scene, &transform, parser.value(gizmoTestOption));
        }
    }
    if (parser.isSet(printersTestOption) && !engine.rootObjects().isEmpty()) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        auto* viewport = window ? window->findChild<ViewportItem*>(QStringLiteral("viewport")) : nullptr;
        if (viewport) {
            runPrinterSelfTest(window, viewport, &scene, &printers, parser.value(printersTestOption));
        }
    }
    if (parser.isSet(resinsTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runResinSelfTest(window, &printers, &resins, parser.value(resinsTestOption));
        }
    }
    if (parser.isSet(sliceTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runSliceSelfTest(window, &scene, &transform, &resins, &slicing, parser.value(sliceTestOption));
        }
    }
    if (parser.isSet(projectTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runProjectSelfTest(window, &scene, &resins, &project, parser.value(projectTestOption));
        }
    }
    if (parser.isSet(viewTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runViewSelfTest(window, window->findChild<ViewportItem*>(QStringLiteral("viewport")), &scene,
                            &supports, &resins, &slicing, parser.value(viewTestOption));
        }
    }
    if (parser.isSet(autoSliceTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runAutoSliceSelfTest(window, &scene, &resins, &slicing, parser.value(autoSliceTestOption));
        }
    }
    if (parser.isSet(exportChecksTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runExportChecksSelfTest(window, window->findChild<ViewportItem*>(QStringLiteral("viewport")), &scene,
                                    &slicing, parser.value(exportChecksTestOption));
        }
    }
    if (parser.isSet(homeTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runHomeSelfTest(window, window->findChild<ViewportItem*>(QStringLiteral("viewport")), &scene, &project,
                            &home, parser.value(homeTestOption));
        }
    }
    if (parser.isSet(panelsTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runPanelsSelfTest(window, window->findChild<ViewportItem*>(QStringLiteral("viewport")), &scene, &slicing,
                              &resins, parser.value(panelsTestOption));
        }
    }
    if (parser.isSet(viewportToolsTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runViewportToolsSelfTest(window, window->findChild<ViewportItem*>(QStringLiteral("viewport")), &scene,
                                     &supports, parser.positionalArguments().value(0),
                                     parser.value(viewportToolsTestOption));
        }
    }
    if (parser.isSet(supportsTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runSupportSelfTest(window, window->findChild<ViewportItem*>(QStringLiteral("viewport")), &scene,
                               &supports, &resins, &slicing, &project, parser.value(supportsTestOption));
        }
    }
    if (parser.isSet(supportEditingTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runSupportEditingSelfTest(window, window->findChild<ViewportItem*>(QStringLiteral("viewport")),
                                      &scene, &supports, &resins, parser.value(supportEditingTestOption));
        }
    }
    if (parser.isSet(treeSupportsTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runTreeSupportsSelfTest(window, window->findChild<ViewportItem*>(QStringLiteral("viewport")),
                                    &scene, &supports, parser.value(treeSupportsTestOption));
        }
    }
    if (parser.isSet(hollowTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runHollowSelfTest(window, &scene, &resins, &slicing, &project, parser.value(hollowTestOption));
        }
    }
    if (parser.isSet(recoveryTestOption) && !engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            runRecoverySelfTest(window, &scene, &project, parser.value(recoveryTestOption));
        }
    }
    if (parser.isSet(copiesOption)) {
        const int copies = parser.value(copiesOption).toInt();
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn =
            QObject::connect(&scene, &SceneController::modelLoaded, &scene, [&scene, copies, conn](double) {
                QObject::disconnect(*conn);
                for (int i = 1; i < copies; ++i) {
                    scene.duplicateSelected();
                }
                scene.arrange();
                scene.clearSelection();
                qInfo("copies: %d models on the plate", scene.count());
            });
    }
    return QGuiApplication::exec();
}
