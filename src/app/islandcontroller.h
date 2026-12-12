#pragma once

// Automatic island check (openspec "support-islands"): about a second after the scene, supports, plate,
// printer or resin change, slices everything in a worker and finds islands. Runs only in the Supports mode
// while the View setting is on. Created in main(); not default-constructible so QML uses this instance.

#include "resintinker/core/islands.hpp"
#include "resintinker/core/markers.hpp"
#include "slicecontroller.h"

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>
#include <memory>
#include <vector>

class QQmlEngine;
class QJSEngine;
class Preferences;
class SupportController;

class IslandController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Islands)
    QML_SINGLETON

    Q_PROPERTY(bool enabled READ enabled NOTIFY stateChanged)   // View setting on and Supports mode
    Q_PROPERTY(bool checking READ checking NOTIFY stateChanged) // a check is pending or running
    Q_PROPERTY(bool checked READ checked NOTIFY islandsChanged) // results are for the current scene
    // The last result is shown (greyed) while a new one is computed.
    Q_PROPERTY(bool stale READ stale NOTIFY islandsChanged)
    Q_PROPERTY(int count READ count NOTIFY islandsChanged)
    Q_PROPERTY(QVariantList islands READ islandList NOTIFY islandsChanged) // {layer, z, area, x, y}

public:
    IslandController(SliceController* slicing, SupportController* supports, Preferences* preferences,
                     QObject* parent = nullptr);
    ~IslandController() override;
    static IslandController* instance();
    static IslandController* create(QQmlEngine*, QJSEngine*);

    bool enabled() const;
    bool checking() const { return m_job != nullptr || m_debounce.isActive(); }
    bool checked() const { return m_checked; }
    // Checks that used the Slice mode's result instead of slicing (for tests).
    int slicesReused() const { return m_slicesReused; }
    bool stale() const { return !m_checked && !m_islands.empty(); }
    // Marker positions with the models' current transforms (markers of removed models are dropped).
    std::vector<resintinker::core::Vec3d> markerPositions() const;
    int count() const { return static_cast<int>(m_islands.size()); }
    QVariantList islandList() const;
    const std::vector<resintinker::core::Island>& islands() const { return m_islands; }

    // Centers the view on island `index` (the viewport handles focusRequested).
    Q_INVOKABLE void focus(int index);
    // Check now (tests; normally debounced).
    Q_INVOKABLE void checkNow();

    static constexpr int kDebounceMs = 1000;

signals:
    void stateChanged();
    void islandsChanged();
    void focusRequested(QVector3D point);
    void checkFinished(); // tests

private:
    struct Job;
    void schedule();
    void start();
    void finish(Job* job, std::vector<resintinker::core::Island> islands,
                std::shared_ptr<const resintinker::core::SliceResult> slice);
    void cancel();
    void clear();

    SliceController* m_slicing;
    SupportController* m_supports;
    Preferences* m_preferences;
    QTimer m_debounce;
    std::shared_ptr<Job> m_job;
    std::vector<std::shared_ptr<Job>> m_retired;
    SliceController::Fingerprint m_resultFingerprint;
    // The last slice of the scene: a min size change (or Islands off/on) re-runs only the detection.
    std::shared_ptr<const resintinker::core::SliceResult> m_slice;
    SliceController::Fingerprint m_sliceFingerprint;
    int m_resultMinPixels = -1;
    bool m_checked = false;
    std::vector<resintinker::core::Island> m_islands;
    std::vector<resintinker::core::AnchoredMarker> m_anchors; // per island
    int m_slicesReused = 0;
};
