#pragma once

#include "resintinker/core/islands.hpp"
#include "resintinker/core/printstats.hpp"
#include "resintinker/core/slicer.hpp"

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

class QQmlEngine;
class QJSEngine;
class SceneController;
class PrinterController;
class ResinController;

// Slicing for QML (singleton `Slicing`): runs the slicer in a worker with progress and cancellation, keeps
// the last result, tracks whether it is outdated, and computes the statistics (instantly on resin edits).
// Created in main(); not default-constructible so QML uses this instance.
class SliceController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Slicing)
    QML_SINGLETON
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(bool hasResult READ hasResult NOTIFY resultChanged)
    Q_PROPERTY(bool outdated READ outdated NOTIFY outdatedChanged)
    Q_PROPERTY(int layerCount READ layerCount NOTIFY resultChanged)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY statsChanged)
    Q_PROPERTY(QString message READ message NOTIFY stateChanged)
    Q_PROPERTY(bool previewActive READ previewActive WRITE setPreviewActive NOTIFY previewChanged)
    Q_PROPERTY(int currentLayer READ currentLayer WRITE setCurrentLayer NOTIFY previewChanged)
    Q_PROPERTY(bool exporting READ exporting NOTIFY exportChanged)
    Q_PROPERTY(double exportProgress READ exportProgress NOTIFY exportProgressChanged)
    Q_PROPERTY(QString exportMessage READ exportMessage NOTIFY exportChanged)
    Q_PROPERTY(bool exportError READ exportError NOTIFY exportChanged)
    // Empty when export is possible; otherwise the reason (no result, outdated, unsupported format).
    Q_PROPERTY(QString exportBlocker READ exportBlocker NOTIFY exportChanged)
    Q_PROPERTY(QString outputExtension READ outputExtension NOTIFY exportChanged)
    // What export writes: "pm3n v517" ("" for an unregistered format) and whether the format is experimental.
    Q_PROPERTY(QString outputFormatLabel READ outputFormatLabel NOTIFY exportChanged)
    Q_PROPERTY(bool outputExperimental READ outputExperimental NOTIFY exportChanged)
    Q_PROPERTY(QString suggestedFileName READ suggestedFileName NOTIFY exportChanged)
    // The last "Open in UVtools" failed because UVtools was not found (the panel offers the releases link).
    Q_PROPERTY(bool uvtoolsMissing READ uvtoolsMissing NOTIFY exportChanged)
    // Automatic slicing (bound to "the Slice mode is shown"): slices when there is no current result, debounced.
    Q_PROPERTY(bool autoSlice READ autoSlice WRITE setAutoSlice NOTIFY autoChanged)
    // Automatic slicing paused after a user cancel or a failure, until the next relevant change or slice().
    Q_PROPERTY(bool held READ held NOTIFY autoChanged)
    // Checks before export: [{id, ok, count, text, confirm}] (ids: volume, islands, cavities, invalidSupports,
    // steepSupports); `confirm`: a warning that asks before exporting.
    Q_PROPERTY(QVariantList checks READ checks NOTIFY checksChanged)
    Q_PROPERTY(QStringList exportWarnings READ exportWarnings NOTIFY checksChanged)

public:
    SliceController(SceneController* scene, PrinterController* printers, ResinController* resins,
                    QObject* parent = nullptr);
    ~SliceController() override;

    static SliceController* instance();
    // What the slice depends on (scene, supports, plate, printer, layer height, AA): equal -> same result.
    struct Fingerprint
    {
        std::vector<const void*> meshes;
        std::vector<double> numbers;
        bool operator==(const Fingerprint&) const = default;
    };
    Fingerprint fingerprint() const;
    resintinker::core::SliceInput makeInput(bool withSupports = true) const;
    static SliceController* create(QQmlEngine*, QJSEngine*);

    bool busy() const { return m_job != nullptr; }
    double progress() const { return m_progressValue; }
    bool hasResult() const { return m_result != nullptr; }
    bool outdated() const { return m_outdated; }
    int layerCount() const { return m_result ? int(m_result->layers.size()) : 0; }
    QVariantMap stats() const { return m_stats; }
    QString message() const { return m_message; }
    bool previewActive() const { return m_previewActive && m_result; }
    void setPreviewActive(bool on);
    int currentLayer() const { return m_currentLayer; }
    void setCurrentLayer(int layer);

    std::shared_ptr<const resintinker::core::SliceResult> result() const { return m_result; }
    // The current result was made from these settings.
    bool resultMatches(const Fingerprint& fp) const { return m_result && m_resultFingerprint == fp; }

    bool exporting() const { return m_export != nullptr; }
    double exportProgress() const { return m_exportProgress; }
    QString exportMessage() const { return m_exportMessage; }
    bool exportError() const { return m_exportError; }
    QString exportBlocker() const;
    QString outputExtension() const;
    QString outputFormatLabel() const;
    bool outputExperimental() const;
    QString suggestedFileName() const;
    // Writes the current result to `file` in the printer's format, in the background.
    Q_INVOKABLE void exportFile(const QUrl& file);
    Q_INVOKABLE void cancelExport();
    // Writes the current result (to the cache folder, unless it was already written and is current) and starts
    // UVtools with it.
    Q_INVOKABLE void openInUvtools();
    bool uvtoolsMissing() const { return m_uvtoolsMissing; }
    // Folder for files opened in UVtools (default: the user cache folder's "uvtools"); tests use their own.
    void setUvtoolsCacheDir(const QString& dir) { m_uvtoolsCacheDir = dir; }
    QString uvtoolsCacheDir() const;
    static constexpr int kUvtoolsCacheFiles = 10;

    Q_INVOKABLE void slice();
    Q_INVOKABLE void cancel();
    bool autoSlice() const { return m_auto; }
    void setAutoSlice(bool on);
    bool held() const { return m_held; }
    // Number of slicing jobs started (for tests).
    int jobsStarted() const { return m_jobsStarted; }
    // Takes a result made elsewhere (the island check) when it matches the current settings and this controller
    // has no current one. The result is immutable and shared.
    void adopt(std::shared_ptr<const resintinker::core::SliceResult> result, const Fingerprint& fingerprint,
               std::vector<resintinker::core::Island> islands = {}, int islandMinPixels = -1);
    // Layer number (1-based in the text), height of the layer top in mm and lit area in mm².
    Q_INVOKABLE QVariantMap layerInfo(int layer) const;
    // The mode where a check's problem is fixed ("transform", "supports", "hollow"), or "" for an unknown id.
    Q_INVOKABLE QString checkMode(const QString& id) const;
    // Points at the first problem of a check: selects the model or supports, frames an island or a cavity.
    Q_INVOKABLE void goToCheck(const QString& id);

    QVariantList checks() const;
    QStringList exportWarnings() const;
    // Islands of the current result (detected with `islandMinPixels()`; -1 while not detected yet).
    const std::vector<resintinker::core::Island>& islands() const { return m_islands; }
    int islandMinPixels() const { return m_islandMinPixels; }

signals:
    void stateChanged();
    void progressChanged();
    void resultChanged();
    void outdatedChanged();
    void statsChanged();
    void previewChanged();
    // Emitted (for tests) when a job ends: finished = true with a result, false when cancelled/refused.
    void sliceFinished(bool ok);
    void exportChanged();
    void exportProgressChanged();
    // Emitted (for tests) when an export ends.
    void exportFinished(bool ok, const QString& path);
    // Emitted (for tests) when UVtools was started with a file.
    void uvtoolsStarted(const QString& program, const QString& file);
    void autoChanged();
    void checksChanged();
    void focusRequested(QVector3D point);
    void islandsDetected(); // tests

private:
    struct Job;
    struct ExportJob;
    struct DetectJob;
    void detectIslands(); // re-runs detection on the current result (minimum size changed)
    int wantedMinPixels() const;
    void finishExport(ExportJob* job, const QString& error, qint64 bytes, const QString& path);
    // Starts writing the current result to `path` (export already allowed); `forUvtools`: open it when written.
    void startExport(const QString& path, bool forUvtools);
    void launchUvtools(const QString& file);
    QString uvtoolsCachePath() const;
    void pruneUvtoolsCache(const QString& keep) const;
    // The last file written from the current result, with what it was written for.
    struct LastWrite
    {
        std::weak_ptr<const resintinker::core::SliceResult> result;
        resintinker::core::ResinProfile resin;
        resintinker::core::PrinterProfile printer;
        QString path;
    };
    bool lastWriteIsCurrent() const;
    void checkOutdated();
    void updateStats();
    void finish(Job* job, std::shared_ptr<resintinker::core::SliceResult> result,
                std::vector<resintinker::core::Island> islands, int minPixels);
    void setResult(std::shared_ptr<const resintinker::core::SliceResult> result, const Fingerprint& fp,
                   std::vector<resintinker::core::Island> islands, int minPixels);
    // Starts the debounce when automatic slicing is on and the result is not current.
    void scheduleAuto();
    bool needsSlice() const;
    void setHeld(bool on);
    void stopJob();
    void startSlice();

    SceneController* m_scene;
    PrinterController* m_printers;
    ResinController* m_resins;
    std::shared_ptr<Job> m_job;
    std::vector<std::shared_ptr<Job>> m_retired; // cancelled jobs finishing in the background
    QTimer m_progressTimer;
    double m_progressValue = 0;
    std::shared_ptr<const resintinker::core::SliceResult> m_result;
    std::vector<double> m_areas;
    std::vector<double> m_elapsed; // time at the end of each layer (current resin), with the statistics
    Fingerprint m_resultFingerprint;
    bool m_outdated = false;
    QVariantMap m_stats;
    QString m_message;
    std::shared_ptr<ExportJob> m_export;
    std::vector<std::shared_ptr<ExportJob>> m_retiredExports;
    double m_exportProgress = 0;
    QString m_exportMessage;
    bool m_exportError = false;
    bool m_exportForUvtools = false;
    bool m_uvtoolsMissing = false;
    QString m_uvtoolsCacheDir;
    std::optional<LastWrite> m_lastWrite;
    bool m_previewActive = false;
    int m_currentLayer = 0;
    bool m_auto = false;
    bool m_held = false;
    Fingerprint m_heldFingerprint;
    QTimer m_autoTimer;
    int m_jobsStarted = 0;
    std::vector<resintinker::core::Island> m_islands;
    int m_islandMinPixels = -1;
    std::shared_ptr<DetectJob> m_detect;
    std::vector<std::shared_ptr<DetectJob>> m_retiredDetects;
};
