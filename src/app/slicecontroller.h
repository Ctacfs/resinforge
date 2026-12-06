#pragma once

#include "resinforge/core/printstats.hpp"
#include "resinforge/core/slicer.hpp"

#include <QObject>
#include <QTimer>
#include <QVariant>
#include <QtQml/qqmlregistration.h>
#include <memory>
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

public:
    SliceController(SceneController* scene, PrinterController* printers, ResinController* resins,
                    QObject* parent = nullptr);
    ~SliceController() override;

    static SliceController* instance();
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

    std::shared_ptr<const resinforge::core::SliceResult> result() const { return m_result; }

    Q_INVOKABLE void slice();
    Q_INVOKABLE void cancel();
    // Layer number (1-based in the text), height of the layer top in mm and lit area in mm².
    Q_INVOKABLE QVariantMap layerInfo(int layer) const;

signals:
    void stateChanged();
    void progressChanged();
    void resultChanged();
    void outdatedChanged();
    void statsChanged();
    void previewChanged();
    // Emitted (for tests) when a job ends: finished = true with a result, false when cancelled/refused.
    void sliceFinished(bool ok);

private:
    struct Job;
    struct Fingerprint
    {
        std::vector<const void*> meshes;
        std::vector<double> numbers;
        bool operator==(const Fingerprint&) const = default;
    };
    Fingerprint fingerprint() const;
    resinforge::core::SliceInput makeInput() const;
    void checkOutdated();
    void updateStats();
    void finish(Job* job, std::shared_ptr<resinforge::core::SliceResult> result);
    void stopJob();

    SceneController* m_scene;
    PrinterController* m_printers;
    ResinController* m_resins;
    std::shared_ptr<Job> m_job;
    std::vector<std::shared_ptr<Job>> m_retired; // cancelled jobs finishing in the background
    QTimer m_progressTimer;
    double m_progressValue = 0;
    std::shared_ptr<const resinforge::core::SliceResult> m_result;
    std::vector<double> m_areas;
    Fingerprint m_resultFingerprint;
    bool m_outdated = false;
    QVariantMap m_stats;
    QString m_message;
    bool m_previewActive = false;
    int m_currentLayer = 0;
};
