#include "projectcontroller.h"

#include "preferences.h"
#include "previews.h"
#include "printercontroller.h"
#include "resincontroller.h"
#include "slicecontroller.h"
#include "resintinker/core/stl.hpp"
#include "viewportitem.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QLockFile>
#include <QQmlEngine>
#include <QSaveFile>
#include <algorithm>
#include <fstream>
#include <future>
#include <map>

using namespace resintinker;

namespace {
ProjectController* s_instance = nullptr;
const QString kRecoveryName = QStringLiteral("recovery.rtproj");
const QString kRecentKey = QStringLiteral("recentProjects");
constexpr int kMaxRecent = 30;     // kept (Home screen)
constexpr int kMenuRecent = 10;    // shown in File → Open Recent

QString localPath(const QUrl& url)
{
    return url.isLocalFile() ? url.toLocalFile() : url.toString();
}

std::optional<std::vector<char>> readFileBytes(const QString& path)
{
    std::ifstream in(path.toStdString(), std::ios::binary | std::ios::ate);
    if (!in) {
        return std::nullopt;
    }
    const auto size = static_cast<std::size_t>(in.tellg());
    in.seekg(0);
    std::vector<char> data(size);
    if (!in.read(data.data(), static_cast<std::streamsize>(size))) {
        return std::nullopt;
    }
    return data;
}
} // namespace

// Everything a save needs, taken on the UI thread (meshes and sources are shared, not copied).
struct ProjectController::SaveSnapshot
{
    struct Object
    {
        std::shared_ptr<const core::Mesh> mesh;
        std::shared_ptr<const core::ModelSource> source;
        QString name;
        core::Placement placement;
        std::shared_ptr<const core::SupportSet> supports;
        std::shared_ptr<const core::HollowState> hollow;
    };
    QString path;
    Kind kind = Kind::Save;
    std::vector<Object> objects;
    std::vector<MissingModel> missing;
    project::ProfileRecord printer;
    project::ProfileRecord resin;
    QString resinStored;
    core::SupportPlate plate;
    QJsonObject camera;
    QString originalPath;
    project::ProjectSummary summary;
};

struct ProjectController::SaveResult
{
    QString error;
    QString path;
    QStringList reserialized; // bundle: models written from memory because their file was gone or changed
};

struct ProjectController::OpenResult
{
    struct Source
    {
        project::SourceRecord record;
        LoadedModel loaded;
        enum Status { Ok, Missing, Changed, Error } status = Ok;
        QString error;
        QString relativeCandidate; // absolute path the relative path pointed to
    };
    QString error;
    QString path;
    project::ProjectDoc doc;
    std::map<QString, Source> sources;
};

// ---------------------------------------------------------------------------------------------

ProjectController::ProjectController(SceneController* scene, PrinterController* printers,
                                     ResinController* resins, const QString& recoveryDir, QObject* parent)
    : QObject(parent), m_scene(scene), m_printers(printers), m_resins(resins), m_recent(kRecentKey, kMaxRecent),
      m_recoveryDir(recoveryDir)
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    m_recent.load();
    if (Preferences* prefs = Preferences::instance()) {
        connect(prefs, &Preferences::projectChanged, this, &ProjectController::restartAutosave);
    }
    auto changed = [this] {
        ++m_changeCounter;
        updateModified();
    };
    connect(m_scene, &SceneController::objectsChanged, this, changed);
    connect(m_scene, &SceneController::missingChanged, this, changed);
    connect(m_printers, &PrinterController::currentChanged, this, changed);
    connect(m_printers, &PrinterController::printerChanged, this, changed);
    connect(m_resins, &ResinController::valuesChanged, this, changed);
    connect(m_resins, &ResinController::currentChanged, this, changed);
    markSaved();

    m_progressTimer.setInterval(50);
    connect(&m_progressTimer, &QTimer::timeout, this, [this] {
        if (!m_job || m_job->total <= 0) {
            return;
        }
        const double p = std::clamp(double(m_job->done.load()) / double(m_job->total), 0.0, 1.0);
        if (p != m_progress) {
            m_progress = p;
            emit progressChanged();
        }
    });

    if (!m_recoveryDir.isEmpty() && QDir().mkpath(m_recoveryDir)) {
        m_lock = std::make_unique<QLockFile>(m_recoveryDir + QStringLiteral("/session.lock"));
        // A lock left by a crashed process is stale (its PID is gone) and is taken over.
        if (m_lock->tryLock(0)) {
            m_recoveryEnabled = true;
            const QFileInfo info(recoveryFile());
            if (info.isFile()) {
                QFile f(info.absoluteFilePath());
                project::Container c;
                QString error;
                if (f.open(QIODevice::ReadOnly) && c.open(f.readAll(), &error)) {
                    m_recoveryAvailable = true;
                    const QString original = c.doc().originalPath;
                    m_recoveryInfo = tr("%1, saved %2")
                                         .arg(original.isEmpty() ? tr("an unsaved project")
                                                                 : QFileInfo(original).fileName(),
                                              QLocale().toString(info.lastModified(), QLocale::ShortFormat));
                } else {
                    QFile::remove(info.absoluteFilePath()); // unreadable: nothing to offer
                }
            }
        } else {
            qInfo("recovery: another ResinTinker instance holds %s; recovery copies are disabled for this one",
                  qPrintable(m_recoveryDir));
        }
    }
    connect(&m_autosave, &QTimer::timeout, this, &ProjectController::writeRecoveryNow);
    restartAutosave();
}

ProjectController::~ProjectController()
{
    if (m_job) {
        m_job->stop.request_stop();
    }
    m_job.reset();
    m_retired.clear(); // joins
    // A normal exit: the user saved or discarded their changes.
    if (m_recoveryEnabled && !m_recoveryAvailable) {
        removeRecoveryFile();
    }
    if (m_lock) {
        m_lock->unlock();
    }
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

ProjectController* ProjectController::instance()
{
    return s_instance;
}

ProjectController* ProjectController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QObject* ProjectController::viewport() const
{
    return m_viewport.data();
}

void ProjectController::setViewport(QObject* viewport)
{
    auto* v = qobject_cast<ViewportItem*>(viewport);
    if (v != m_viewport) {
        m_viewport = v;
        emit viewportChanged();
    }
}

QString ProjectController::recoveryFile() const
{
    return m_recoveryDir.isEmpty() ? QString() : m_recoveryDir + QLatin1Char('/') + kRecoveryName;
}

QString ProjectController::displayName() const
{
    return m_filePath.isEmpty() ? tr("Untitled") : QFileInfo(m_filePath).completeBaseName();
}

namespace {
// .rtproj, or .rfproj from ResinForge (before the rename).
bool hasProjectExtension(const QString& path)
{
    return path.endsWith(QStringLiteral(".rtproj"), Qt::CaseInsensitive) ||
           path.endsWith(QStringLiteral(".rfproj"), Qt::CaseInsensitive);
}
} // namespace

bool ProjectController::isProjectFile(const QUrl& url)
{
    return hasProjectExtension(localPath(url));
}

QString ProjectController::suggestedFileName() const
{
    if (!m_filePath.isEmpty()) {
        return QFileInfo(m_filePath).completeBaseName() + QStringLiteral(".rtproj"); // .rfproj files are saved as .rtproj
    }
    const auto& objs = m_scene->scene().objects();
    const QString base = objs.empty()
                             ? QStringLiteral("project")
                             : QFileInfo(QString::fromStdString(objs.front().name)).completeBaseName();
    return base + QStringLiteral(".rtproj");
}

void ProjectController::setMessage(const QString& text, bool error)
{
    m_message = text;
    m_messageError = error;
    emit messageChanged();
}

void ProjectController::clearMessage()
{
    setMessage({}, false);
}

void ProjectController::setFilePath(const QString& path)
{
    if (path != m_filePath) {
        m_filePath = path;
        emit fileChanged();
    }
}

void ProjectController::addRecent(const QString& path)
{
    m_recent.add(path);
    emit recentChanged();
}

void ProjectController::removeRecent(const QString& path)
{
    if (m_recent.remove(path)) {
        emit recentChanged();
    }
}

// ---------------------------------------------------------------------------------------------
// Modified state (design D5)

void ProjectController::markSaved()
{
    m_savedState = m_scene->scene().state();
    m_savedMissing = m_scene->missing().size();
    m_savedPrinter = m_printers->currentId();
    m_savedResin = project::resinChecksum(m_resins->effective());
    m_forceModified = false;
    updateModified();
}

void ProjectController::updateModified()
{
    const bool modified = m_forceModified || !(m_scene->scene().state() == m_savedState) ||
                          m_scene->missing().size() != m_savedMissing ||
                          m_printers->currentId() != m_savedPrinter ||
                          project::resinChecksum(m_resins->effective()) != m_savedResin;
    if (modified != m_modified) {
        m_modified = modified;
        emit modifiedChanged();
    }
}

// ---------------------------------------------------------------------------------------------
// Jobs

void ProjectController::setBusy(std::shared_ptr<Job> job)
{
    const bool wasBusy = busy();
    m_job = std::move(job);
    m_progress = 0;
    emit progressChanged();
    if (m_job) {
        m_progressTimer.start();
    } else {
        m_progressTimer.stop();
    }
    if (busy() != wasBusy) {
        emit busyChanged();
    } else if (m_job && !m_job->background) {
        emit busyChanged(); // the text changed
    }
}

void ProjectController::retireJob()
{
    std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->finished.load(); });
    const bool wasBusy = busy();
    if (m_job) {
        m_retired.push_back(std::move(m_job));
    }
    m_progressTimer.stop();
    m_progress = 0;
    emit progressChanged();
    if (wasBusy) {
        emit busyChanged();
    }
}

void ProjectController::cancel()
{
    if (!m_job) {
        return;
    }
    m_job->stop.request_stop();
    const Kind kind = m_job->kind;
    retireJob();
    if (kind == Kind::Save || kind == Kind::Bundle) {
        setMessage(tr("Saving cancelled."), false);
        emit saved(false, {});
    } else if (kind == Kind::Open || kind == Kind::OpenRecovery) {
        setMessage(tr("Opening cancelled."), false);
        emit opened(false, {});
    }
}

std::shared_ptr<ProjectController::SaveSnapshot> ProjectController::snapshot(const QString& path, Kind kind)
{
    auto s = std::make_shared<SaveSnapshot>();
    s->path = path;
    s->kind = kind;
    for (const core::SceneObject& o : m_scene->scene().objects()) {
        s->objects.push_back(
            {o.mesh, o.source, QString::fromStdString(o.name), o.placement, o.supports, o.hollow});
    }
    s->missing = m_scene->missing();
    s->plate = m_scene->scene().plate();
    const core::PrinterProfile& printer = m_printers->current();
    s->printer = {m_printers->currentId(), QString::fromStdString(printer.name),
                  project::printerChecksum(printer), project::printerValues(printer)};
    const core::ResinProfile& resin = m_resins->effective();
    s->resin = {m_resins->currentId(), QString::fromStdString(resin.name), project::resinChecksum(resin),
                project::resinValues(resin)};
    s->resinStored = project::resinChecksum(m_resins->stored());
    if (m_viewport) {
        s->camera = QJsonObject::fromVariantMap(m_viewport->cameraState());
    }
    if (kind == Kind::Recovery) {
        s->originalPath = m_filePath;
    }
    s->summary.models = int(s->objects.size() + s->missing.size());
    s->summary.printer = s->printer.name;
    s->summary.resin = s->resin.name;
    if (m_slicing && m_slicing->hasResult() && !m_slicing->outdated() && !m_slicing->busy()) {
        s->summary.printSeconds = m_slicing->stats().value(QStringLiteral("printSeconds")).toDouble();
        s->summary.layers = m_slicing->layerCount();
    }
    return s;
}

void ProjectController::startSave(const QString& path, Kind kind)
{
    if (m_job) {
        if (m_job->background) {
            m_job->stop.request_stop(); // a recovery copy gives way to the user's action
            retireJob();
        } else {
            return;
        }
    }
    std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->finished.load(); });
    auto snap = snapshot(path, kind);
    auto job = std::make_shared<Job>();
    job->kind = kind;
    job->background = kind == Kind::Recovery;
    job->text = kind == Kind::Bundle ? tr("Saving bundle…") : tr("Saving project…");
    for (const auto& o : snap->objects) {
        if (o.source && o.source->embedded()) {
            job->total += static_cast<qint64>(o.source->bytes->size());
        } else if (kind == Kind::Bundle && o.source) {
            job->total += static_cast<qint64>(o.source->size);
        }
    }
    setBusy(job);
    if (!job->background) {
        clearMessage();
    }
    Job* raw = job.get();
    QPointer<ProjectController> self(this);
    job->thread = std::jthread([raw, snap, self] {
        auto result = std::make_shared<SaveResult>();
        result->path = snap->path;
        const QString dir = QFileInfo(snap->path).absolutePath();
        const bool bundle = snap->kind == Kind::Bundle;
        project::ProjectDoc doc;
        doc.appVersion = QStringLiteral("ResinTinker " RESINTINKER_VERSION);
        doc.printer = snap->printer;
        doc.resin = snap->resin;
        doc.resinStoredChecksum = snap->resinStored;
        doc.camera = snap->camera;
        doc.originalPath = snap->originalPath;
        doc.summary = snap->summary;
        std::vector<project::EmbeddedFile> files;
        if (snap->kind != Kind::Recovery) {
            // Home screen preview: the models as placed (recovery copies are not shown there).
            std::vector<Previews::PlacedMesh> placed;
            for (const auto& o : snap->objects) {
                placed.push_back({o.mesh.get(), o.placement});
            }
            const QByteArray png = Previews::toPng(Previews::render(placed));
            if (!png.isEmpty()) {
                files.push_back({QString::fromLatin1(project::kThumbnailEntry),
                                 std::make_shared<const std::vector<char>>(png.begin(), png.end())});
            }
        }
        std::map<const void*, QString> keys; // source (or mesh) -> key
        int next = 1;
        auto embed = [&](project::SourceRecord& rec, std::shared_ptr<const std::vector<char>> bytes,
                         const QString& extension) {
            rec.embedded = true;
            rec.extension = extension.isEmpty() ? QStringLiteral("stl") : extension;
            rec.sha256 = project::sha256Hex(*bytes);
            rec.size = static_cast<qint64>(bytes->size());
            rec.entry = project::embeddedEntry(rec.sha256, rec.extension);
            files.push_back({rec.entry, std::move(bytes)});
        };
        for (const auto& o : snap->objects) {
            const void* identity = o.source ? static_cast<const void*>(o.source.get()) : o.mesh.get();
            auto found = keys.find(identity);
            if (found == keys.end()) {
                project::SourceRecord rec;
                rec.key = QStringLiteral("m%1").arg(next++);
                const QString file = o.source ? QString::fromStdString(o.source->path) : QString();
                const QString ext =
                    o.source ? QString::fromStdString(o.source->extension) : QStringLiteral("stl");
                if (o.source && o.source->embedded()) {
                    embed(rec, o.source->bytes, ext);
                } else if (o.source && !file.isEmpty() && !bundle) {
                    rec.relative = project::relativePath(dir, file);
                    rec.absolute = file;
                    rec.sha256 = QString::fromStdString(o.source->sha256);
                    rec.size = static_cast<qint64>(o.source->size);
                    rec.extension = ext;
                } else {
                    // Bundle (or no file at all): the original bytes if the file is unchanged, else the mesh.
                    std::shared_ptr<const std::vector<char>> bytes;
                    if (o.source && !file.isEmpty()) {
                        if (auto data = readFileBytes(file);
                            data && project::sha256Hex(*data) == QString::fromStdString(o.source->sha256)) {
                            bytes = std::make_shared<const std::vector<char>>(std::move(*data));
                        }
                    }
                    if (!bytes) {
                        bytes = std::make_shared<const std::vector<char>>(core::writeBinaryStl(*o.mesh));
                        if (o.source && !file.isEmpty()) {
                            result->reserialized.push_back(o.name);
                        }
                        embed(rec, bytes, QStringLiteral("stl"));
                    } else {
                        embed(rec, bytes, ext);
                    }
                }
                found = keys.emplace(identity, rec.key).first;
                doc.sources.push_back(rec);
            }
            doc.models.push_back({found->second, o.name, o.placement, o.supports, o.hollow});
        }
        // Missing linked models are written back unchanged, pointing at the same file from the new location.
        for (const MissingModel& m : snap->missing) {
            const auto same =
                std::find_if(doc.sources.begin(), doc.sources.end(), [&](const project::SourceRecord& r) {
                    return !r.embedded && r.absolute == m.source.absolute && r.sha256 == m.source.sha256;
                });
            QString key;
            if (same != doc.sources.end()) {
                key = same->key;
            } else {
                project::SourceRecord rec = m.source;
                rec.key = QStringLiteral("x%1").arg(next++);
                // After opening, `relative` holds the absolute path where the relative link pointed.
                const bool resolved =
                    !m.source.relative.isEmpty() && QFileInfo(m.source.relative).isAbsolute();
                rec.relative = project::relativePath(dir, resolved ? m.source.relative : m.source.absolute);
                key = rec.key;
                doc.sources.push_back(rec);
            }
            doc.models.push_back({key, m.name, m.placement, m.supports, m.hollow});
        }
        doc.supportPlate = snap->plate;

        QSaveFile out(snap->path);
        QString error;
        if (!out.open(QIODevice::WriteOnly)) {
            result->error = QObject::tr("Cannot write %1: %2").arg(snap->path, out.errorString());
        } else if (!project::writeContainer(&out, doc, files, &error, raw->stop.get_token(), &raw->done)) {
            out.cancelWriting();
            result->error = error == QLatin1String("cancelled")
                                ? error
                                : QObject::tr("Cannot write %1: %2").arg(snap->path, error);
        } else if (raw->stop.stop_requested()) {
            out.cancelWriting();
            result->error = QStringLiteral("cancelled");
        } else if (!out.commit()) {
            result->error = QObject::tr("Cannot write %1: %2").arg(snap->path, out.errorString());
        }
        raw->finished = true;
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, raw, result] {
                if (self) {
                    self->finishSave(raw, result);
                }
            },
            Qt::QueuedConnection);
    });
}

void ProjectController::finishSave(Job* job, const std::shared_ptr<SaveResult>& result)
{
    if (!m_job || m_job.get() != job) {
        std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->finished.load(); });
        return; // cancelled or superseded
    }
    const Kind kind = job->kind;
    retireJob();
    const bool ok = result->error.isEmpty();
    if (kind == Kind::Recovery) {
        emit recoveryWritten(ok);
        if (!ok && result->error != QLatin1String("cancelled")) {
            qWarning("recovery copy failed: %s", qPrintable(result->error));
        }
        return;
    }
    if (!ok) {
        setMessage(result->error == QLatin1String("cancelled") ? tr("Saving cancelled.") : result->error,
                   true);
        emit saved(false, {});
        return;
    }
    QString text = tr("Saved %1").arg(QFileInfo(result->path).fileName());
    if (kind == Kind::Save) {
        setFilePath(QFileInfo(result->path).absoluteFilePath());
        markSaved();
        m_recoveryCounter = m_changeCounter;
        removeRecoveryFile();
    }
    if (!result->reserialized.isEmpty()) {
        text += tr(" — written from memory because the file was missing or changed: %1")
                    .arg(result->reserialized.join(QStringLiteral(", ")));
    }
    addRecent(result->path);
    setMessage(text, false);
    emit saved(true, result->path);
}

bool ProjectController::save()
{
    if (m_filePath.isEmpty()) {
        return false;
    }
    startSave(m_filePath, Kind::Save);
    return true;
}

void ProjectController::saveAs(const QUrl& url)
{
    QString path = localPath(url);
    if (!hasProjectExtension(path)) {
        path += QStringLiteral(".rtproj");
    }
    startSave(path, Kind::Save);
}

void ProjectController::saveBundle(const QUrl& url)
{
    QString path = localPath(url);
    if (!hasProjectExtension(path)) {
        path += QStringLiteral(".rtproj");
    }
    startSave(path, Kind::Bundle);
}

void ProjectController::writeRecoveryNow()
{
    const Preferences* prefs = Preferences::instance();
    if (!m_recoveryEnabled || m_recoveryAvailable || (prefs && !prefs->project().autosave) || !m_modified ||
        m_recoveryCounter == m_changeCounter || m_job) {
        return;
    }
    m_recoveryCounter = m_changeCounter;
    startSave(recoveryFile(), Kind::Recovery);
}

void ProjectController::restartAutosave()
{
    const Preferences* prefs = Preferences::instance();
    const core::ProjectSettings settings = prefs ? prefs->project() : core::ProjectSettings{};
    if (m_recoveryEnabled && settings.autosave) {
        m_autosave.start(settings.autosaveMinutes * 60 * 1000);
    } else {
        m_autosave.stop();
        if (m_recoveryEnabled && !m_recoveryAvailable && !settings.autosave) {
            removeRecoveryFile();
        }
    }
}

void ProjectController::removeRecoveryFile()
{
    if (!m_recoveryDir.isEmpty()) {
        QFile::remove(recoveryFile());
    }
}

// ---------------------------------------------------------------------------------------------
// Open

void ProjectController::open(const QUrl& url)
{
    startOpen(localPath(url), Kind::Open);
}

void ProjectController::startOpen(const QString& path, Kind kind)
{
    if (m_job) {
        if (!m_job->background) {
            return;
        }
        m_job->stop.request_stop();
        retireJob();
    }
    std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->finished.load(); });
    auto job = std::make_shared<Job>();
    job->kind = kind;
    job->text = tr("Opening %1…").arg(QFileInfo(path).fileName());
    setBusy(job);
    clearMessage();
    Job* raw = job.get();
    QPointer<ProjectController> self(this);
    job->thread = std::jthread([raw, path, self] {
        auto result = std::make_shared<OpenResult>();
        result->path = QFileInfo(path).absoluteFilePath();
        QFile file(path);
        project::Container container;
        QString error;
        if (!file.open(QIODevice::ReadOnly)) {
            result->error = QObject::tr("Cannot open %1: %2").arg(path, file.errorString());
        } else if (!container.open(file.readAll(), &error)) {
            result->error = QObject::tr("Cannot open %1: %2").arg(QFileInfo(path).fileName(), error);
        } else {
            result->doc = container.doc();
            const QString dir = QFileInfo(path).absolutePath();
            for (const auto& s : result->doc.sources) {
                raw->total += s.size;
            }
            // Load the sources in parallel.
            std::vector<std::future<OpenResult::Source>> futures;
            for (const project::SourceRecord& rec : result->doc.sources) {
                futures.push_back(std::async(std::launch::async, [rec, dir, &container, raw]() {
                    OpenResult::Source src;
                    src.record = rec;
                    src.relativeCandidate = rec.relative.isEmpty()
                                                ? QString()
                                                : QDir::cleanPath(QDir(dir).absoluteFilePath(rec.relative));
                    if (raw->stop.stop_requested()) {
                        src.status = OpenResult::Source::Error;
                        return src;
                    }
                    QString err;
                    if (rec.embedded) {
                        auto bytes = container.read(rec.entry, &err);
                        if (!bytes) {
                            src.status = OpenResult::Source::Error;
                            src.error = err;
                            return src;
                        }
                        src.loaded = loadModelBytes(std::move(*bytes), {}, rec.extension, true);
                    } else {
                        const QString found = project::resolveLinked(rec, dir);
                        if (found.isEmpty()) {
                            src.status = OpenResult::Source::Missing;
                            return src;
                        }
                        src.loaded = loadModelFile(found, false);
                    }
                    raw->done.fetch_add(rec.size);
                    if (!src.loaded.mesh.ok()) {
                        src.status = OpenResult::Source::Error;
                        src.error = QString::fromStdString(src.loaded.mesh.error().message);
                    } else if (!rec.embedded && !rec.sha256.isEmpty() &&
                               QString::fromStdString(src.loaded.source->sha256) != rec.sha256) {
                        src.status = OpenResult::Source::Changed;
                    }
                    return src;
                }));
            }
            for (auto& f : futures) {
                OpenResult::Source src = f.get();
                result->sources.emplace(src.record.key, std::move(src));
            }
            if (raw->stop.stop_requested()) {
                result->error = QStringLiteral("cancelled");
            }
        }
        raw->finished = true;
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, raw, result] {
                if (self) {
                    self->finishOpen(raw, result);
                }
            },
            Qt::QueuedConnection);
    });
}

void ProjectController::finishOpen(Job* job, const std::shared_ptr<OpenResult>& result)
{
    if (!m_job || m_job.get() != job) {
        std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->finished.load(); });
        return;
    }
    const Kind kind = job->kind;
    retireJob();
    if (!result->error.isEmpty()) {
        if (result->error != QLatin1String("cancelled")) {
            setMessage(result->error, true);
        }
        emit opened(false, {});
        return;
    }
    const project::ProjectDoc& doc = result->doc;
    std::vector<core::SceneObject> objects;
    std::vector<MissingModel> missing;
    std::set<const core::ModelSource*> changed;
    std::map<QString, std::shared_ptr<const core::Mesh>> meshes;
    QStringList missingNames;
    QStringList changedNames;
    QStringList errors;
    for (const project::ModelRecord& m : doc.models) {
        auto it = result->sources.find(m.source);
        if (it == result->sources.end()) {
            continue;
        }
        OpenResult::Source& src = it->second;
        if (src.status == OpenResult::Source::Missing || src.status == OpenResult::Source::Error) {
            MissingModel mm{m.name, m.placement, src.record, m.supports, m.hollow};
            if (!src.relativeCandidate.isEmpty()) {
                mm.source.relative = src.relativeCandidate; // absolute until saved again
            }
            missing.push_back(std::move(mm));
            if (src.status == OpenResult::Source::Missing) {
                missingNames.push_back(m.name);
            } else {
                errors.push_back(QStringLiteral("%1: %2").arg(m.name, src.error));
            }
            continue;
        }
        auto& mesh = meshes[m.source];
        if (!mesh) {
            mesh = std::make_shared<const core::Mesh>(std::move(src.loaded.mesh).value());
        }
        core::SceneObject o;
        o.mesh = mesh;
        o.name = m.name.toStdString();
        o.placement = m.placement;
        o.source = src.loaded.source;
        o.supports = m.supports;
        o.hollow = m.hollow;
        if (src.status == OpenResult::Source::Changed) {
            changed.insert(o.source.get());
            changedNames.push_back(m.name);
        }
        objects.push_back(std::move(o));
    }
    missingNames.removeDuplicates();
    changedNames.removeDuplicates();
    m_scene->replaceAll(std::move(objects), std::move(missing), std::move(changed), doc.supportPlate);
    if (m_viewport) {
        if (doc.camera.isEmpty()) {
            m_viewport->fitView();
        } else {
            m_viewport->setCameraState(doc.camera.toVariantMap());
        }
    }
    restoreProfiles(doc);
    if (kind == Kind::OpenRecovery) {
        setFilePath(doc.originalPath);
        markSaved();
        m_forceModified = true;
        updateModified();
        m_recoveryAvailable = false;
        emit recoveryChanged();
        m_recoveryCounter = 0; // write a fresh copy at the next tick
    } else {
        setFilePath(result->path);
        markSaved();
        addRecent(result->path);
        m_recoveryCounter = m_changeCounter;
        if (!m_recoveryAvailable) {
            removeRecoveryFile();
        }
    }
    QStringList notes;
    if (!missingNames.isEmpty()) {
        notes << tr("Not found: %1 (use \"Locate…\" in the model list)")
                     .arg(missingNames.join(QStringLiteral(", ")));
    }
    if (!changedNames.isEmpty()) {
        notes << tr("Changed since the project was saved: %1").arg(changedNames.join(QStringLiteral(", ")));
    }
    if (!errors.isEmpty()) {
        notes << tr("Could not be read: %1").arg(errors.join(QStringLiteral("; ")));
    }
    if (notes.isEmpty()) {
        clearMessage();
    } else {
        setMessage(notes.join(QStringLiteral("\n")), true);
    }
    emit opened(true, result->path);
}

void ProjectController::newProject()
{
    if (m_job && !m_job->background) {
        return;
    }
    m_scene->replaceAll({}, {}, {});
    setFilePath({});
    m_profileWarnings.clear();
    emit profileWarningsChanged();
    markSaved();
    m_recoveryCounter = m_changeCounter;
    if (!m_recoveryAvailable) {
        removeRecoveryFile();
    }
    clearMessage();
    if (m_viewport) {
        m_viewport->resetView();
    }
}

void ProjectController::restoreRecovery()
{
    if (!m_recoveryAvailable) {
        return;
    }
    startOpen(recoveryFile(), Kind::OpenRecovery);
}

void ProjectController::discardRecovery()
{
    if (!m_recoveryAvailable) {
        return;
    }
    m_recoveryAvailable = false;
    removeRecoveryFile();
    emit recoveryChanged();
}

// ---------------------------------------------------------------------------------------------
// Profiles (design D4)

void ProjectController::applyResinValues(const core::ResinProfile& values)
{
    m_resins->reset();
    const core::ResinProfile& base = m_resins->stored();
    for (const core::ResinNumberField& f : core::resinNumberFields()) {
        if (f.get(values) != f.get(base)) {
            m_resins->setField(QString::fromLatin1(f.key), f.get(values));
        }
    }
}

void ProjectController::restoreProfiles(const project::ProjectDoc& doc)
{
    m_profileWarnings.clear();
    m_projectPrinter.reset();
    m_projectResin.reset();
    auto diffList = [](const std::vector<project::FieldDiff>& diffs) {
        QVariantList out;
        for (const auto& d : diffs) {
            out.push_back(QVariantMap{{QStringLiteral("field"), d.field},
                                      {QStringLiteral("project"), d.projectValue},
                                      {QStringLiteral("local"), d.localValue}});
        }
        return out;
    };

    core::PrinterProfile printer;
    if (doc.printer.present() && project::printerFromValues(doc.printer.values, printer)) {
        const auto* entry = m_printers->store().find(doc.printer.id);
        if (entry && project::printerChecksum(entry->profile) == doc.printer.checksum) {
            m_printers->select(doc.printer.id);
        } else {
            // An identical profile under another id (e.g. imported from this project before)?
            const auto& entries = m_printers->store().entries();
            const auto same = std::find_if(entries.begin(), entries.end(), [&](const auto& e) {
                return project::printerChecksum(e.profile) == doc.printer.checksum;
            });
            if (same != entries.end()) {
                m_printers->select(same->id);
            } else {
                if (entry) {
                    m_printers->select(doc.printer.id); // keep the local profile until the user chooses
                }
                m_projectPrinter = printer;
                m_projectPrinterId = doc.printer.id;
                m_profileWarnings.push_back(QVariantMap{
                    {QStringLiteral("kind"), QStringLiteral("printer")},
                    {QStringLiteral("name"), doc.printer.name},
                    {QStringLiteral("missing"), entry == nullptr},
                    {QStringLiteral("diffs"),
                     entry ? diffList(project::printerDiff(printer, entry->profile)) : QVariantList{}}});
            }
        }
    }

    core::ResinProfile resin;
    if (doc.resin.present() && project::resinFromValues(doc.resin.values, resin)) {
        const auto* entry = m_resins->store().find(doc.resin.id);
        if (entry && project::resinChecksum(entry->profile) == doc.resinStoredChecksum) {
            m_resins->select(doc.resin.id);
            applyResinValues(resin); // restores the project's unsaved edits
        } else {
            if (entry) {
                m_resins->select(doc.resin.id);
            }
            m_projectResin = resin;
            m_projectResinId = doc.resin.id;
            m_profileWarnings.push_back(QVariantMap{
                {QStringLiteral("kind"), QStringLiteral("resin")},
                {QStringLiteral("name"), doc.resin.name},
                {QStringLiteral("missing"), entry == nullptr},
                {QStringLiteral("diffs"),
                 diffList(project::resinDiff(resin, entry ? entry->profile : m_resins->effective()))}});
        }
    }
    emit profileWarningsChanged();
}

void ProjectController::useProjectProfiles()
{
    if (m_projectPrinter) {
        const QString checksum = project::printerChecksum(*m_projectPrinter);
        const auto& entries = m_printers->store().entries();
        const auto same = std::find_if(entries.begin(), entries.end(), [&](const auto& e) {
            return project::printerChecksum(e.profile) == checksum;
        });
        if (same != entries.end()) {
            m_printers->select(same->id);
        } else {
            core::PrinterProfile p = *m_projectPrinter;
            p.name += " (" + displayName().toStdString() + ")";
            const QString id = m_printers->importProfile(p);
            if (!id.isEmpty()) {
                m_printers->select(id);
            } else {
                setMessage(tr("Could not import the printer profile from the project."), true);
            }
        }
    }
    if (m_projectResin) {
        if (m_resins->store().find(m_projectResinId)) {
            m_resins->select(m_projectResinId);
        }
        applyResinValues(*m_projectResin);
    }
    keepLocalProfiles(); // clears the pending choice
    markSaved();         // the project's own values: not a change
}

void ProjectController::keepLocalProfiles()
{
    m_projectPrinter.reset();
    m_projectResin.reset();
    if (!m_profileWarnings.isEmpty()) {
        m_profileWarnings.clear();
        emit profileWarningsChanged();
    }
}

// ---------------------------------------------------------------------------------------------
// Model list actions

void ProjectController::setEmbedded(int row, bool embedded)
{
    const core::SceneObject* o = m_scene->objectAtRow(row);
    if (!o || !o->source || o->source->embedded() == embedded) {
        return;
    }
    auto next = std::make_shared<core::ModelSource>(*o->source);
    if (embedded) {
        const QString path = QString::fromStdString(o->source->path);
        auto data = path.isEmpty() ? std::nullopt : readFileBytes(path);
        if (data && project::sha256Hex(*data) == QString::fromStdString(o->source->sha256)) {
            next->bytes = std::make_shared<const std::vector<char>>(std::move(*data));
        } else {
            auto bytes = core::writeBinaryStl(*o->mesh);
            next->sha256 = project::sha256Hex(bytes).toStdString();
            next->size = bytes.size();
            next->extension = "stl";
            next->bytes = std::make_shared<const std::vector<char>>(std::move(bytes));
            setMessage(tr("%1: the file was missing or changed; the model is embedded from memory.")
                           .arg(QString::fromStdString(o->name)),
                       false);
        }
    } else {
        if (next->path.empty() || !QFileInfo::exists(QString::fromStdString(next->path))) {
            setMessage(
                tr("%1 has no file to link to; it stays embedded.").arg(QString::fromStdString(o->name)),
                true);
            return;
        }
        next->bytes.reset();
    }
    m_scene->replaceSource(o->source.get(), std::move(next));
}

void ProjectController::locate(int row, const QUrl& file)
{
    if (!m_scene->isMissingRow(row)) {
        return;
    }
    const QString path = localPath(file);
    LoadedModel loaded = loadModelFile(path, false);
    if (!loaded.mesh.ok()) {
        setMessage(tr("Cannot open %1: %2")
                       .arg(QFileInfo(path).fileName(), QString::fromStdString(loaded.mesh.error().message)),
                   true);
        return;
    }
    m_scene->resolveMissing(row, std::move(loaded));
    if (m_scene->missing().empty()) {
        clearMessage();
    }
}

QStringList ProjectController::recentProjects() const
{
    return m_recent.paths(kMenuRecent);
}
