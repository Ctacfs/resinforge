#include "islandcontroller.h"

#include "backgroundwork.h"
#include "preferences.h"
#include "printercontroller.h"
#include "resincontroller.h"
#include "resultmarkers.h"
#include "scenecontroller.h"
#include "supportcontroller.h"

#include <QJSEngine>
#include <QPointer>
#include <atomic>
#include <chrono>
#include <stop_token>
#include <thread>

namespace core = resintinker::core;

namespace {
IslandController* s_instance = nullptr;
}

struct IslandController::Job
{
    std::stop_source stop;
    std::atomic<bool> done{false};
    SliceController::Fingerprint fingerprint;
    int minPixels = 2;
    std::shared_ptr<const core::SliceResult> cached; // reuse instead of slicing (same fingerprint)
    std::vector<core::AnchorFrame> frames;           // model transforms the result refers to
    std::jthread thread;                             // last member: joined first on destruction
};

IslandController::IslandController(SliceController* slicing, SupportController* supports,
                                   Preferences* preferences, QObject* parent)
    : QObject(parent), m_slicing(slicing), m_supports(supports), m_preferences(preferences)
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(kDebounceMs);
    connect(&m_debounce, &QTimer::timeout, this, &IslandController::start);
    if (SceneController* scene = SceneController::instance()) {
        connect(scene, &SceneController::objectsChanged, this, &IslandController::schedule);
    }
    if (PrinterController* printers = PrinterController::instance()) {
        connect(printers, &PrinterController::printerChanged, this, &IslandController::schedule);
    }
    if (ResinController* resins = ResinController::instance()) {
        connect(resins, &ResinController::valuesChanged, this, &IslandController::schedule);
        connect(resins, &ResinController::currentChanged, this, &IslandController::schedule);
    }
    if (m_supports) {
        connect(m_supports, &SupportController::activeChanged, this, &IslandController::schedule);
        connect(m_supports, &SupportController::plateChanged, this, &IslandController::schedule);
    }
    if (m_preferences) {
        connect(m_preferences, &Preferences::viewChanged, this, &IslandController::schedule);
    }
}

IslandController::~IslandController()
{
    cancel();
    m_retired.clear(); // joins
    s_instance = nullptr;
}

IslandController* IslandController::instance()
{
    return s_instance;
}

IslandController* IslandController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

bool IslandController::enabled() const
{
    return m_preferences && m_preferences->view().islands && m_supports && m_supports->active();
}

QVariantList IslandController::islandList() const
{
    QVariantList out;
    out.reserve(static_cast<qsizetype>(m_islands.size()));
    for (const core::Island& i : m_islands) {
        out.push_back(QVariantMap{{QStringLiteral("layer"), i.layer + 1},
                                  {QStringLiteral("z"), i.z},
                                  {QStringLiteral("area"), i.areaMm2},
                                  {QStringLiteral("x"), i.center.x},
                                  {QStringLiteral("y"), i.center.y}});
    }
    return out;
}

std::vector<core::Vec3d> IslandController::markerPositions() const
{
    SceneController* scene = SceneController::instance();
    return scene ? anchoredPositions(*scene, m_anchors) : std::vector<core::Vec3d>{};
}

void IslandController::schedule()
{
    if (!enabled()) {
        cancel();
        m_debounce.stop();
        clear();
        emit stateChanged();
        return;
    }
    // Nothing changed since the last result (e.g. a view change other than the island settings): keep it.
    if (!m_job && m_checked && m_resultMinPixels == m_preferences->view().islandMinPixels &&
        m_slicing->fingerprint() == m_resultFingerprint) {
        if (m_debounce.isActive()) {
            m_debounce.stop();
            emit stateChanged();
        }
        return;
    }
    // The Slice mode's current result already has its islands: show them at once, no quiet period.
    if (m_slicing->resultMatches(m_slicing->fingerprint()) &&
        m_slicing->islandMinPixels() == m_preferences->view().islandMinPixels) {
        m_debounce.stop();
        start();
        return;
    }
    cancel(); // restart after the quiet period
    if (m_checked) {
        m_checked = false;
        emit islandsChanged();
    }
    m_debounce.start();
    emit stateChanged();
}

void IslandController::checkNow()
{
    m_debounce.stop();
    start();
}

void IslandController::start()
{
    std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->done.load(); });
    cancel();
    if (!enabled()) {
        emit stateChanged();
        return;
    }
    SceneController* scene = SceneController::instance();
    if (!scene || scene->scene().objects().empty()) {
        clear();
        m_checked = true;
        m_resultFingerprint = m_slicing->fingerprint();
        m_resultMinPixels = m_preferences->view().islandMinPixels;
        emit islandsChanged();
        emit stateChanged();
        emit checkFinished();
        return;
    }
    auto job = std::make_shared<Job>();
    job->fingerprint = m_slicing->fingerprint();
    job->minPixels = m_preferences->view().islandMinPixels;
    job->frames = anchorFrames(*scene);
    if (m_slice && m_sliceFingerprint == job->fingerprint) {
        job->cached = m_slice;
    } else if (m_slicing->resultMatches(job->fingerprint)) {
        job->cached = m_slicing->result(); // the Slice mode's current result: same input, no new slice
        m_slice.reset();
        ++m_slicesReused;
        if (m_slicing->islandMinPixels() == job->minPixels) {
            // Its islands too: shown at once, without detection.
            m_job = job;
            job->done = true;
            finish(job.get(), m_slicing->islands(), job->cached);
            return;
        }
    } else {
        m_slice.reset(); // stale: free it before slicing again
    }
    core::SliceInput input = job->cached ? core::SliceInput{} : m_slicing->makeInput();
    m_job = job;
    QPointer<IslandController> self(this);
    Job* raw = job.get();
    job->thread = std::jthread([raw, input = std::move(input), self] {
        const auto t0 = std::chrono::steady_clock::now();
        const std::stop_token stop = raw->stop.get_token();
        std::vector<core::Island> found;
        bool ok = false;
        std::shared_ptr<const core::SliceResult> slice = raw->cached;
        if (!slice) {
            if (auto fresh = core::slice(input, nullptr, stop, backgroundThreads())) {
                slice = std::make_shared<const core::SliceResult>(std::move(*fresh));
            }
        }
        if (slice) {
            const auto t1 = std::chrono::steady_clock::now();
            core::IslandOptions options;
            options.minPixels = raw->minPixels;
            found = core::findIslands(*slice, options, stop);
            ok = !stop.stop_requested();
            const auto t2 = std::chrono::steady_clock::now();
            if (ok) {
                qInfo("islands: %zu found (slice %s, detection %.0f ms)", found.size(),
                      raw->cached
                          ? "reused"
                          : qPrintable(QStringLiteral("%1 ms").arg(
                                std::chrono::duration<double, std::milli>(t1 - t0).count(), 0, 'f', 0)),
                      std::chrono::duration<double, std::milli>(t2 - t1).count());
            }
        } else {
            ok = !stop.stop_requested(); // nothing printable: no islands
        }
        raw->done = true;
        if (ok && self) {
            QMetaObject::invokeMethod(
                self.data(),
                [self, raw, found = std::move(found), slice = std::move(slice)]() mutable {
                    if (self) {
                        self->finish(raw, std::move(found), std::move(slice));
                    }
                },
                Qt::QueuedConnection);
        }
    });
    emit stateChanged();
}

void IslandController::finish(Job* job, std::vector<core::Island> islands,
                              std::shared_ptr<const core::SliceResult> slice)
{
    if (!m_job || m_job.get() != job) {
        std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->done.load(); });
        return; // superseded
    }
    m_resultFingerprint = job->fingerprint;
    m_resultMinPixels = job->minPixels;
    m_slice = std::move(slice);
    m_sliceFingerprint = job->fingerprint;
    // The Slice mode shows it (and its islands) without slicing again.
    m_slicing->adopt(m_slice, m_sliceFingerprint, islands, job->minPixels);
    m_retired.push_back(std::move(m_job));
    m_job.reset();
    m_islands = std::move(islands);
    m_anchors.clear();
    for (const core::Island& i : m_islands) {
        m_anchors.push_back(core::anchorMarker(i.center, job->frames));
    }
    m_checked = true;
    emit islandsChanged();
    emit stateChanged();
    emit checkFinished();
    std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->done.load(); });
    // The scene may have changed while checking.
    if (!(m_slicing->fingerprint() == m_resultFingerprint)) {
        schedule();
    }
}

void IslandController::cancel()
{
    if (!m_job) {
        return;
    }
    m_job->stop.request_stop();
    m_retired.push_back(std::move(m_job));
    m_job.reset();
}

void IslandController::clear()
{
    if (!m_islands.empty() || m_checked) {
        m_islands.clear();
        m_anchors.clear();
        m_checked = false;
        emit islandsChanged();
    }
}

void IslandController::focus(int index)
{
    if (index < 0 || index >= count()) {
        return;
    }
    core::Vec3d c = m_islands[std::size_t(index)].center;
    if (SceneController* scene = SceneController::instance();
        scene && std::size_t(index) < m_anchors.size()) {
        const auto pos = anchoredPositions(*scene, {m_anchors[std::size_t(index)]});
        if (!pos.empty()) {
            c = pos[0]; // where the island is now (a stale result follows its model)
        }
    }
    emit focusRequested(QVector3D(float(c.x), float(c.y), float(c.z)));
}
