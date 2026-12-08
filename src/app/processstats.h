#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// The app's own resident memory and CPU use for the performance overlay. Samples once per second while `active`;
// nothing runs otherwise.
class ProcessStats : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(double residentMb READ residentMb NOTIFY sampled)
    Q_PROPERTY(double cpuSeconds READ cpuSeconds NOTIFY sampled)
    // Share of all cores over the last second, 0..100.
    Q_PROPERTY(double cpuPercent READ cpuPercent NOTIFY sampled)
    Q_PROPERTY(int cores READ cores CONSTANT)

public:
    explicit ProcessStats(QObject* parent = nullptr);

    bool active() const { return m_timer.isActive(); }
    void setActive(bool on);
    double residentMb() const { return m_residentMb; }
    double cpuSeconds() const { return m_cpuSeconds; }
    double cpuPercent() const { return m_cpuPercent; }
    int cores() const { return m_cores; }

    // Current values straight from the OS (-1 when unavailable).
    static double queryResidentBytes();
    static double queryCpuSeconds();

signals:
    void activeChanged();
    void sampled();

private:
    void sample();

    QTimer m_timer;
    QElapsedTimer m_wall;
    double m_residentMb = 0;
    double m_cpuSeconds = 0;
    double m_cpuPercent = 0;
    double m_lastCpu = -1;
    int m_cores = 1;
};
