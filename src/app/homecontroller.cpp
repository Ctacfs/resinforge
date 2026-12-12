#include "homecontroller.h"

#include "previews.h"
#include "projectcontroller.h"
#include "resintinker/core/stl.hpp"
#include "resintinker/project/project.hpp"
#include "scenecontroller.h"

#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QQmlEngine>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <set>

namespace core = resintinker::core;
namespace project = resintinker::project;

namespace {
HomeController* s_instance = nullptr;
const QString kModelsKey = QStringLiteral("recentModels");

QString sizeText(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

QString timeText(const QDateTime& t)
{
    return t.isValid() ? QLocale().toString(t.toLocalTime(), QLocale::ShortFormat) : QString();
}

bool writeFile(const QString& path, const QByteArray& bytes)
{
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit();
}

} // namespace

HomeController::HomeController(SceneController* scene, ProjectController* projects, QObject* parent)
    : QObject(parent), m_scene(scene), m_projectController(projects), m_models(kModelsKey, kMaxModels),
      m_cacheDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/home"))
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    m_models.load();
    connect(m_scene, &SceneController::fileAdded, this, [this](const QString& path) {
        m_models.add(path);
        refresh();
    });
    if (m_projectController) {
        connect(m_projectController, &ProjectController::recentChanged, this, &HomeController::refresh);
    }
    m_worker = std::jthread([this](std::stop_token stop) { workerLoop(stop); });
    pruneCache();
    refresh();
}

HomeController::~HomeController()
{
    m_worker.request_stop();
    m_cv.notify_all();
    if (m_worker.joinable()) {
        m_worker.join();
    }
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

HomeController* HomeController::instance()
{
    return s_instance;
}

HomeController* HomeController::create(QQmlEngine*, QJSEngine*)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

int HomeController::pending() const
{
    std::lock_guard lock(m_mutex);
    return int(m_queued.size());
}

void HomeController::setCacheDir(const QString& dir)
{
    m_cacheDir = dir;
    refresh();
}

QString HomeController::cacheBase(const QString& path) const
{
    const QByteArray key = QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex();
    return m_cacheDir + QLatin1Char('/') + QString::fromLatin1(key);
}

QVariantMap HomeController::card(const QString& path, const QDateTime& used, bool isProject)
{
    const QFileInfo fi(path);
    QVariantMap c;
    c[QStringLiteral("path")] = path;
    c[QStringLiteral("url")] = QUrl::fromLocalFile(path).toString();
    c[QStringLiteral("name")] = isProject ? fi.completeBaseName() : fi.fileName();
    c[QStringLiteral("folder")] = QDir::toNativeSeparators(fi.absolutePath());
    c[QStringLiteral("exists")] = fi.isFile();
    c[QStringLiteral("used")] = timeText(used);
    c[QStringLiteral("preview")] = QString();
    c[QStringLiteral("pending")] = false;
    if (isProject) {
        for (const char* k : {"models", "printSeconds", "layers", "missingModels"}) {
            c[QString::fromLatin1(k)] = -1;
        }
    } else {
        for (const char* k : {"triangles", "sizeX", "sizeY", "sizeZ"}) {
            c[QString::fromLatin1(k)] = -1;
        }
    }
    if (!fi.isFile()) {
        return c;
    }
    const qint64 size = fi.size();
    const qint64 mtime = fi.lastModified().toMSecsSinceEpoch();
    c[QStringLiteral("modified")] = timeText(fi.lastModified());
    c[QStringLiteral("size")] = sizeText(size);
    const QString base = cacheBase(path);
    QFile meta(base + QStringLiteral(".json"));
    QJsonObject o;
    if (meta.open(QIODevice::ReadOnly)) {
        o = QJsonDocument::fromJson(meta.readAll()).object();
    }
    const bool valid = !o.isEmpty() && o.value(QStringLiteral("size")).toInteger() == size &&
                       o.value(QStringLiteral("mtime")).toInteger() == mtime &&
                       o.value(QStringLiteral("project")).toBool() == isProject;
    if (!valid) {
        c[QStringLiteral("pending")] = true;
        enqueue({path, isProject, size, mtime});
        return c;
    }
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (it.key() != QLatin1String("size") && it.key() != QLatin1String("mtime")) {
            c[it.key()] = it.value().toVariant();
        }
    }
    if (o.value(QStringLiteral("preview")).toBool() && QFileInfo::exists(base + QStringLiteral(".png"))) {
        QUrl url = QUrl::fromLocalFile(base + QStringLiteral(".png"));
        url.setQuery(QStringLiteral("v=%1").arg(mtime)); // a changed file gets a new image
        c[QStringLiteral("preview")] = url.toString();
    }
    return c;
}

void HomeController::refresh()
{
    m_projectCards.clear();
    m_modelCards.clear();
    if (m_projectController) {
        for (const RecentList::Entry& e : m_projectController->recentEntries()) {
            m_projectCards.append(card(e.path, e.used, true));
        }
    }
    for (const RecentList::Entry& e : m_models.entries()) {
        m_modelCards.append(card(e.path, e.used, false));
    }
    emit cardsChanged();
}

void HomeController::removeModel(const QString& path)
{
    if (m_models.remove(path)) {
        QFile::remove(cacheBase(path) + QStringLiteral(".png"));
        QFile::remove(cacheBase(path) + QStringLiteral(".json"));
        refresh();
    }
}

void HomeController::removeProject(const QString& path)
{
    if (m_projectController) {
        m_projectController->removeRecent(path); // refresh() follows from recentChanged
    }
}

void HomeController::showInFolder(const QString& path) const
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

void HomeController::enqueue(Job job)
{
    {
        std::lock_guard lock(m_mutex);
        if (m_queued.contains(job.path)) {
            return;
        }
        m_queued.append(job.path);
        m_queue.push_back(std::move(job));
    }
    m_cv.notify_one();
}

void HomeController::workerLoop(std::stop_token stop)
{
    while (!stop.stop_requested()) {
        Job job;
        {
            std::unique_lock lock(m_mutex);
            if (!m_cv.wait(lock, stop, [this] { return !m_queue.empty(); })) {
                return;
            }
            job = m_queue.front();
            m_queue.pop_front();
        }
        runJob(job);
        QMetaObject::invokeMethod(
            this,
            [this, path = job.path] {
                {
                    std::lock_guard lock(m_mutex);
                    m_queued.removeAll(path);
                }
                refresh();
                emit previewReady(path);
            },
            Qt::QueuedConnection);
    }
}

// Worker thread: makes the preview and details of one file and writes them to the cache.
void HomeController::runJob(const Job& job) const
{
    QDir().mkpath(m_cacheDir);
    const QString base = cacheBase(job.path);
    QJsonObject meta{{QStringLiteral("size"), job.size}, {QStringLiteral("mtime"), job.mtime},
                     {QStringLiteral("project"), job.project}, {QStringLiteral("preview"), false}};
    QFile in(job.path);
    QByteArray bytes;
    if (in.open(QIODevice::ReadOnly)) {
        bytes = in.readAll();
    }
    QByteArray png;
    if (job.project) {
        project::Container c;
        QString error;
        if (!bytes.isEmpty() && c.open(bytes, &error)) {
            const project::ProjectSummary& s = c.doc().summary;
            meta.insert(QStringLiteral("models"), s.models >= 0 ? s.models : int(c.doc().models.size()));
            meta.insert(QStringLiteral("printer"), s.printer.isEmpty() ? c.doc().printer.name : s.printer);
            meta.insert(QStringLiteral("resin"), s.resin.isEmpty() ? c.doc().resin.name : s.resin);
            meta.insert(QStringLiteral("printSeconds"), s.printSeconds);
            meta.insert(QStringLiteral("layers"), s.layers);
            const QString dir = QFileInfo(job.path).absolutePath();
            std::set<QString> missingKeys;
            for (const project::SourceRecord& src : c.doc().sources) {
                if (!src.embedded && project::resolveLinked(src, dir).isEmpty()) {
                    missingKeys.insert(src.key);
                }
            }
            int missing = 0;
            for (const project::ModelRecord& m : c.doc().models) {
                missing += missingKeys.count(m.source) ? 1 : 0;
            }
            meta.insert(QStringLiteral("missingModels"), missing);
            if (auto thumb = c.read(QString::fromLatin1(project::kThumbnailEntry), &error)) {
                png = QByteArray(thumb->data(), qsizetype(thumb->size()));
            }
        } else {
            meta.insert(QStringLiteral("error"), error);
        }
    } else {
        const auto mesh = core::parseStl(std::span<const char>(bytes.constData(), std::size_t(bytes.size())));
        if (mesh.ok()) {
            const core::Mesh& m = mesh.value();
            const core::Vec3 size = m.bounds().size();
            meta.insert(QStringLiteral("triangles"), qint64(m.triangleCount()));
            meta.insert(QStringLiteral("sizeX"), double(size.x));
            meta.insert(QStringLiteral("sizeY"), double(size.y));
            meta.insert(QStringLiteral("sizeZ"), double(size.z));
            png = Previews::toPng(Previews::render(m));
        } else {
            meta.insert(QStringLiteral("error"), QString::fromStdString(mesh.error().message));
        }
    }
    if (!png.isEmpty() && writeFile(base + QStringLiteral(".png"), png)) {
        meta.insert(QStringLiteral("preview"), true);
    }
    writeFile(base + QStringLiteral(".json"), QJsonDocument(meta).toJson(QJsonDocument::Compact));
}

void HomeController::pruneCache() const
{
    std::set<QString> keep;
    auto add = [&](const QString& path) {
        keep.insert(QFileInfo(cacheBase(path)).fileName());
    };
    for (const RecentList::Entry& e : m_models.entries()) {
        add(e.path);
    }
    if (m_projectController) {
        for (const RecentList::Entry& e : m_projectController->recentEntries()) {
            add(e.path);
        }
    }
    const QDir dir(m_cacheDir);
    for (const QFileInfo& f : dir.entryInfoList({QStringLiteral("*.png"), QStringLiteral("*.json")}, QDir::Files)) {
        if (!keep.count(f.completeBaseName())) {
            QFile::remove(f.absoluteFilePath());
        }
    }
}
