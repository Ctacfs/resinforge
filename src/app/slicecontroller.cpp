#include "slicecontroller.h"

#include "printercontroller.h"
#include "resincontroller.h"
#include "resinforge/core/formats/anycubic.hpp"
#include "scenecontroller.h"
#include "supportcontroller.h"

#include <QFileInfo>
#include <QJSEngine>
#include <QPointer>
#include <QQmlEngine>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

using namespace resinforge;

namespace {
SliceController* s_instance = nullptr;

QString formatDuration(double seconds)
{
    const auto total = qint64(std::llround(seconds));
    const qint64 h = total / 3600, m = (total % 3600) / 60, s = total % 60;
    if (h > 0) {
        return QStringLiteral("%1 h %2 min").arg(h).arg(m, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1 min %2 s").arg(m).arg(s, 2, 10, QLatin1Char('0'));
}
} // namespace

struct SliceController::Job
{
    core::SliceProgress progress;
    std::stop_source stop;
    std::atomic<bool> done{false};
    Fingerprint fingerprint;
    std::jthread thread; // last member: joined first on destruction
};

struct SliceController::ExportJob
{
    core::SliceProgress progress;
    std::stop_source stop;
    std::atomic<bool> done{false};
    std::jthread thread;
};

SliceController::SliceController(SceneController* scene, PrinterController* printers, ResinController* resins,
                                 QObject* parent)
    : QObject(parent), m_scene(scene), m_printers(printers), m_resins(resins)
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    m_progressTimer.setInterval(50);
    connect(&m_progressTimer, &QTimer::timeout, this, [this] {
        if (!m_job) {
            return;
        }
        const int total = m_job->progress.layersTotal.load();
        const double p = total > 0 ? double(m_job->progress.layersDone.load()) / total : 0.0;
        if (p != m_progressValue) {
            m_progressValue = p;
            emit progressChanged();
        }
    });
    auto* exportTimer = new QTimer(this);
    exportTimer->setInterval(50);
    exportTimer->start();
    connect(exportTimer, &QTimer::timeout, this, [this] {
        if (!m_export) {
            return;
        }
        const int total = m_export->progress.layersTotal.load();
        const double p = total > 0 ? double(m_export->progress.layersDone.load()) / total : 0.0;
        if (p != m_exportProgress) {
            m_exportProgress = p;
            emit exportProgressChanged();
        }
    });
    connect(this, &SliceController::resultChanged, this, &SliceController::exportChanged);
    connect(this, &SliceController::outdatedChanged, this, &SliceController::exportChanged);
    connect(this, &SliceController::stateChanged, this, &SliceController::exportChanged);
    if (printers) {
        connect(printers, &PrinterController::currentChanged, this, &SliceController::exportChanged);
        connect(printers, &PrinterController::printerChanged, this, &SliceController::exportChanged);
    }
    if (scene) {
        connect(scene, &SceneController::objectsChanged, this, &SliceController::exportChanged);
    }
    if (m_scene) {
        connect(m_scene, &SceneController::objectsChanged, this, &SliceController::checkOutdated);
    }
    if (m_printers) {
        connect(m_printers, &PrinterController::printerChanged, this, [this] {
            checkOutdated();
            updateStats(); // unsupported options change the estimate
        });
    }
    if (m_resins) {
        connect(m_resins, &ResinController::valuesChanged, this, [this] {
            checkOutdated();
            updateStats();
        });
        connect(m_resins, &ResinController::currentChanged, this, [this] {
            checkOutdated();
            updateStats();
        });
    }
    // Automatic slicing: the same changes that outdate a result schedule a slice (resin fields commit on Enter or
    // focus loss, so typing does not slice; the debounce merges quick changes).
    m_autoTimer.setSingleShot(true);
    m_autoTimer.setInterval(300);
    connect(&m_autoTimer, &QTimer::timeout, this, [this] {
        if (m_auto && !m_held && needsSlice()) {
            startSlice();
        }
    });
    if (m_scene) {
        connect(m_scene, &SceneController::objectsChanged, this, &SliceController::scheduleAuto);
    }
    if (m_printers) {
        connect(m_printers, &PrinterController::printerChanged, this, &SliceController::scheduleAuto);
    }
    if (m_resins) {
        connect(m_resins, &ResinController::valuesChanged, this, &SliceController::scheduleAuto);
        connect(m_resins, &ResinController::currentChanged, this, &SliceController::scheduleAuto);
    }
}

void SliceController::setAutoSlice(bool on)
{
    if (on == m_auto) {
        return;
    }
    m_auto = on;
    if (!on) {
        m_autoTimer.stop();
    }
    emit autoChanged();
    scheduleAuto();
}

bool SliceController::needsSlice() const
{
    if (!m_scene || m_scene->scene().objects().empty()) {
        return false;
    }
    const Fingerprint fp = fingerprint();
    if (m_job) {
        return !(m_job->fingerprint == fp);
    }
    return !m_result || !(m_resultFingerprint == fp);
}

void SliceController::setHeld(bool on)
{
    if (on != m_held) {
        m_held = on;
        emit autoChanged();
    }
}

void SliceController::scheduleAuto()
{
    if (!m_auto) {
        return;
    }
    if (m_held && !(fingerprint() == m_heldFingerprint)) {
        setHeld(false); // a relevant change after a cancel or a failure
    }
    if (!m_held && needsSlice()) {
        m_autoTimer.start(); // restarts the debounce
    }
}

void SliceController::adopt(std::shared_ptr<const core::SliceResult> result, const Fingerprint& fp)
{
    if (!result || !(fp == fingerprint()) || (m_result && m_resultFingerprint == fp)) {
        return;
    }
    if (m_job) {
        if (!(m_job->fingerprint == fp)) {
            return; // slicing something newer
        }
        stopJob(); // the same slice is already made
    }
    m_autoTimer.stop();
    setResult(std::move(result), fp);
    emit stateChanged();
}

SliceController::~SliceController()
{
    stopJob();
    m_retired.clear(); // joins
    if (m_export) {
        m_export->stop.request_stop();
    }
    m_export.reset();
    m_retiredExports.clear();
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

SliceController* SliceController::instance()
{
    return s_instance;
}

SliceController* SliceController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

core::SliceInput SliceController::makeInput(bool withSupports) const
{
    const core::ResinProfile& resin = m_resins->effective();
    core::SliceInput in =
        core::SliceInput::forPrinter(m_printers->current(), resin.layerHeightMm, resin.antiAliasing);
    in.xyCompensationMm = resin.xyCompensationMm;
    in.elephantFootMm = resin.elephantFootMm;
    in.bottomLayers = resin.bottomLayers;
    if (SupportController* s = SupportController::instance()) {
        in.bvhs = &s->bvhs(); // Through holes
    }
    for (const auto& o : m_scene->scene().objects()) {
        const core::WorldTransform w = m_scene->worldTransform(o);
        core::SliceObject so;
        so.mesh = o.mesh;
        so.linear = w.linear;
        so.translation = w.translation;
        so.hollow = core::makeSliceHollow(o.hollow.get(), w.linear, w.translation);
        so.tag = o.id;
        in.objects.push_back(std::move(so));
    }
    if (withSupports) {
        if (SupportController* s = SupportController::instance()) {
            for (auto& mesh : s->sliceMeshes()) {
                core::SliceObject so;
                so.mesh = std::move(mesh);
                in.objects.push_back(std::move(so));
            }
        }
    }
    return in;
}

SliceController::Fingerprint SliceController::fingerprint() const
{
    Fingerprint f;
    const core::SliceInput in = makeInput(false);
    // Supports by identity (snapshots replace a support set on every change) plus the raft/lift settings.
    for (const auto& o : m_scene->scene().objects()) {
        f.meshes.push_back(o.supports && !o.supports->supports.empty() ? o.supports.get() : nullptr);
        // Hollow state by identity too (replaced on every change), only while it changes the layers.
        f.meshes.push_back(o.hollowed() ? o.hollow.get() : nullptr);
    }
    const core::SupportPlate& plate = m_scene->scene().plate();
    f.numbers.insert(f.numbers.end(), {double(plate.raft), double(plate.raftMerged), plate.raftThickness,
                                       plate.raftMargin, plate.raftChamfer, plate.lift});
    f.numbers.insert(f.numbers.end(), {double(in.resolutionX), double(in.resolutionY), in.screenWidthMm,
                                       in.screenDepthMm, in.layerHeightMm, double(in.antiAliasing)});
    // Size compensation; the bottom layer count only matters with an elephant foot compensation.
    f.numbers.insert(f.numbers.end(), {in.xyCompensationMm, in.elephantFootMm,
                                       in.elephantFootMm != 0 ? double(in.bottomLayers) : 0.0});
    for (const auto& o : in.objects) {
        f.meshes.push_back(o.mesh.get());
        for (const auto& row : o.linear.m) {
            f.numbers.insert(f.numbers.end(), row.begin(), row.end());
        }
        f.numbers.insert(f.numbers.end(), {o.translation.x, o.translation.y, o.translation.z});
    }
    return f;
}

void SliceController::checkOutdated()
{
    if (!m_result) {
        return;
    }
    const bool outdated = !(fingerprint() == m_resultFingerprint);
    if (outdated != m_outdated) {
        m_outdated = outdated;
        emit outdatedChanged();
    }
}

void SliceController::updateStats()
{
    if (!m_result) {
        m_elapsed.clear();
        if (!m_stats.isEmpty()) {
            m_stats.clear();
            emit statsChanged();
        }
        return;
    }
    // As the printer will run it (unsupported bottom options take their normal value).
    const core::ResinProfile resin = core::printerAdjusted(m_resins->effective(), m_printers->current());
    const core::PrintStats s = core::computeStats(resin, m_areas, m_result->layerHeightMm);
    m_elapsed = core::elapsedSeconds(resin, int(m_areas.size()));
    m_stats = {{QStringLiteral("layers"), s.layers},
               {QStringLiteral("heightMm"), s.heightMm},
               {QStringLiteral("volumeMl"), s.volumeMl},
               {QStringLiteral("largestAreaMm2"), s.largestAreaMm2},
               {QStringLiteral("printSeconds"), s.printSeconds},
               {QStringLiteral("printTime"), formatDuration(s.printSeconds)},
               {QStringLiteral("sliceSeconds"), m_result->seconds},
               {QStringLiteral("trapped"), static_cast<int>(m_result->trapped.size())}};
    emit statsChanged();
}

void SliceController::stopJob()
{
    if (!m_job) {
        return;
    }
    m_job->stop.request_stop();
    m_retired.push_back(std::move(m_job));
    m_job.reset();
    m_progressTimer.stop();
}

void SliceController::slice()
{
    setHeld(false); // an explicit slice resumes automatic slicing
    startSlice();
}

void SliceController::startSlice()
{
    m_autoTimer.stop();
    // Drop retired jobs that have ended (joining them is instant).
    std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->done.load(); });
    stopJob();
    if (m_scene->scene().objects().empty()) {
        m_heldFingerprint = fingerprint();
        m_message = tr("Nothing to slice: the plate is empty.");
        emit stateChanged();
        emit sliceFinished(false);
        return;
    }
    auto job = std::make_shared<Job>();
    job->fingerprint = fingerprint();
    core::SliceInput input = makeInput();
    m_job = job;
    ++m_jobsStarted;
    m_message.clear();
    m_progressValue = 0;
    QPointer<SliceController> self(this);
    Job* raw = job.get();
    job->thread = std::jthread([raw, input = std::move(input), self] {
        auto result = core::slice(input, &raw->progress, raw->stop.get_token());
        std::shared_ptr<core::SliceResult> shared =
            result ? std::make_shared<core::SliceResult>(std::move(*result)) : nullptr;
        raw->done = true;
        if (self) {
            QMetaObject::invokeMethod(
                self.data(),
                [self, raw, shared] {
                    if (self) {
                        self->finish(raw, shared);
                    }
                },
                Qt::QueuedConnection);
        }
    });
    m_progressTimer.start();
    emit stateChanged();
    emit progressChanged();
}

void SliceController::finish(Job* job, std::shared_ptr<core::SliceResult> result)
{
    if (!m_job || m_job.get() != job) {
        std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->done.load(); });
        return; // a cancelled job
    }
    const Fingerprint fp = job->fingerprint;
    m_retired.push_back(std::move(m_job));
    m_job.reset();
    m_progressTimer.stop();
    if (!result) {
        m_message = tr("Slicing failed: the models are outside the printable area or below the plate.");
        m_heldFingerprint = fp; // no automatic retry until something changes
        setHeld(true);
        emit stateChanged();
        emit sliceFinished(false);
        return;
    }
    setResult(result, fp);
    emit stateChanged();
    emit sliceFinished(true);
    std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->done.load(); });
    scheduleAuto(); // the scene may have changed while slicing
}

void SliceController::setResult(std::shared_ptr<const core::SliceResult> result, const Fingerprint& fp)
{
    m_result = result;
    m_resultFingerprint = fp;
    m_message.clear();
    m_exportMessage.clear();
    m_exportError = false;
    m_areas.clear();
    m_areas.reserve(result->layers.size());
    for (std::size_t i = 0; i < result->layers.size(); ++i) {
        m_areas.push_back(result->layerAreaMm2(i));
    }
    m_progressValue = 1;
    m_currentLayer = std::clamp(m_currentLayer, 0, int(result->layers.size()) - 1);
    emit progressChanged();
    emit resultChanged();
    emit previewChanged();
    updateStats();
    const bool wasOutdated = m_outdated;
    m_outdated = false;
    checkOutdated(); // the scene may have changed while slicing
    if (wasOutdated != m_outdated) {
        emit outdatedChanged();
    }
}

void SliceController::cancel()
{
    if (!m_job) {
        return;
    }
    stopJob();
    m_autoTimer.stop();
    m_heldFingerprint = fingerprint();
    setHeld(true); // no automatic slicing until the next relevant change
    m_message = tr("Slicing cancelled.");
    emit stateChanged();
    emit sliceFinished(false);
}

void SliceController::setPreviewActive(bool on)
{
    if (on != m_previewActive) {
        m_previewActive = on;
        emit previewChanged();
    }
}

void SliceController::setCurrentLayer(int layer)
{
    layer = std::clamp(layer, 0, std::max(0, layerCount() - 1));
    if (layer != m_currentLayer) {
        m_currentLayer = layer;
        emit previewChanged();
    }
}

QVariantMap SliceController::layerInfo(int layer) const
{
    if (!m_result || layer < 0 || layer >= layerCount()) {
        return {};
    }
    const std::size_t i = std::size_t(layer);
    const double elapsed = i < m_elapsed.size() ? m_elapsed[i] : 0.0;
    const double total = m_elapsed.empty() ? 0.0 : m_elapsed.back();
    return {{QStringLiteral("number"), layer + 1},
            {QStringLiteral("heightMm"), double(layer + 1) * m_result->layerHeightMm},
            {QStringLiteral("areaMm2"), m_areas[std::size_t(layer)]},
            {QStringLiteral("elapsedS"), elapsed},
            {QStringLiteral("totalS"), total},
            // "after 1 h 12 min of 2 h 43 min": when this layer is finished.
            {QStringLiteral("elapsedText"),
             tr("after %1 of %2").arg(formatDuration(elapsed), formatDuration(total))}};
}

QString SliceController::outputExtension() const
{
    return m_printers ? QString::fromStdString(m_printers->current().outputFormat) : QString();
}

QString SliceController::suggestedFileName() const
{
    QString base = QStringLiteral("print");
    if (m_scene && !m_scene->scene().objects().empty()) {
        base = QFileInfo(QString::fromStdString(m_scene->scene().objects().front().name)).completeBaseName();
    }
    return base + QLatin1Char('.') + outputExtension();
}

QString SliceController::exportBlocker() const
{
    if (busy()) {
        return tr("Slicing in progress.");
    }
    if (!m_result) {
        return tr("Slice first.");
    }
    if (m_outdated) {
        return tr("The slice result is outdated: slice again.");
    }
    const QString ext = outputExtension();
    if (!core::anycubic::machineFor(ext.toStdString())) {
        return tr("The \"%1\" format of this printer profile cannot be written yet. For the Anycubic Photon "
                  "Mono 4K, set the output format to \"pwma\" in Manage printers.")
            .arg(ext);
    }
    return {};
}

void SliceController::exportFile(const QUrl& file)
{
    const QString blocker = exportBlocker();
    if (!blocker.isEmpty() || m_export) {
        m_exportMessage = blocker.isEmpty() ? tr("An export is already running.") : blocker;
        m_exportError = true;
        emit exportChanged();
        emit exportFinished(false, {});
        return;
    }
    std::erase_if(m_retiredExports, [](const std::shared_ptr<ExportJob>& j) { return j->done.load(); });
    QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    const QString suffix = QLatin1Char('.') + outputExtension();
    if (!path.endsWith(suffix, Qt::CaseInsensitive)) {
        path += suffix;
    }
    core::anycubic::ExportInput in;
    in.resin = m_resins->effective();
    in.printer = m_printers->current();
    in.stats = core::computeStats(core::printerAdjusted(in.resin, in.printer), m_areas, m_result->layerHeightMm);
    auto result = m_result;
    auto job = std::make_shared<ExportJob>();
    m_export = job;
    m_exportProgress = 0;
    m_exportMessage.clear();
    m_exportError = false;
    QPointer<SliceController> self(this);
    ExportJob* raw = job.get();
    job->thread = std::jthread([raw, in, result, path, self]() mutable {
        in.layers = result.get();
        in.preview = core::anycubic::makePreview(*result);
        std::vector<std::uint8_t> bytes;
        QString error;
        qint64 size = 0;
        if (auto err = core::anycubic::write(in, bytes, &raw->progress, raw->stop.get_token())) {
            error = QString::fromStdString(*err);
        } else {
            QSaveFile out(path);
            if (!out.open(QIODevice::WriteOnly) ||
                out.write(reinterpret_cast<const char*>(bytes.data()), qint64(bytes.size())) < 0) {
                error = QObject::tr("Cannot write %1: %2").arg(path, out.errorString());
                out.cancelWriting();
            } else if (raw->stop.stop_requested()) {
                out.cancelWriting();
                error = QStringLiteral("cancelled");
            } else if (!out.commit()) {
                error = QObject::tr("Cannot write %1: %2").arg(path, out.errorString());
            } else {
                size = qint64(bytes.size());
            }
        }
        raw->done = true;
        if (self) {
            QMetaObject::invokeMethod(
                self.data(),
                [self, raw, error, size, path] {
                    if (self) {
                        self->finishExport(raw, error, size, path);
                    }
                },
                Qt::QueuedConnection);
        }
    });
    emit exportChanged();
}

void SliceController::finishExport(ExportJob* job, const QString& error, qint64 bytes, const QString& path)
{
    if (!m_export || m_export.get() != job) {
        std::erase_if(m_retiredExports, [](const std::shared_ptr<ExportJob>& j) { return j->done.load(); });
        return; // cancelled earlier
    }
    m_retiredExports.push_back(std::move(m_export));
    m_export.reset();
    const bool ok = error.isEmpty();
    m_exportError = !ok;
    m_exportMessage =
        ok ? tr("Saved %1 (%2 MB)").arg(QFileInfo(path).fileName()).arg(double(bytes) / 1e6, 0, 'f', 1)
           : (error == QLatin1String("cancelled") ? tr("Export cancelled.") : error);
    m_exportProgress = ok ? 1.0 : 0.0;
    emit exportProgressChanged();
    emit exportChanged();
    emit exportFinished(ok, ok ? path : QString());
    std::erase_if(m_retiredExports, [](const std::shared_ptr<ExportJob>& j) { return j->done.load(); });
}

void SliceController::cancelExport()
{
    if (!m_export) {
        return;
    }
    m_export->stop.request_stop();
    m_retiredExports.push_back(std::move(m_export));
    m_export.reset();
    m_exportMessage = tr("Export cancelled.");
    m_exportError = false;
    emit exportChanged();
    emit exportFinished(false, {});
}
