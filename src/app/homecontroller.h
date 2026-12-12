#pragma once

// Home screen (QML singleton `Home`): recent projects and model files as cards with previews and details.
// Previews and details are made on one worker thread and cached in <cache>/home (renewed when a file's size or
// modification time changes); the UI thread only reads small cache files.

#include "recentlist.h"

#include <QObject>
#include <QPointer>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

class QQmlEngine;
class QJSEngine;
class SceneController;
class ProjectController;

class HomeController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Home)
    QML_SINGLETON
    // Cards: {path, name, exists, used, modified, size, preview (file URL or ""), pending, details...}.
    // Projects add {models, printer, resin, printSeconds, layers, missingModels}; models add
    // {triangles, sizeX, sizeY, sizeZ}; unknown numbers are -1.
    Q_PROPERTY(QVariantList projects READ projects NOTIFY cardsChanged)
    Q_PROPERTY(QVariantList models READ models NOTIFY cardsChanged)
    // Jobs still to run (previews being made).
    Q_PROPERTY(int pending READ pending NOTIFY cardsChanged)

public:
    HomeController(SceneController* scene, ProjectController* projects, QObject* parent = nullptr);
    ~HomeController() override;

    static HomeController* instance();
    static HomeController* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    QVariantList projects() const { return m_projectCards; }
    QVariantList models() const { return m_modelCards; }
    int pending() const;

    // Folder for cached previews and details (default: the user cache folder's "home"); tests use their own.
    void setCacheDir(const QString& dir);
    QString cacheDir() const { return m_cacheDir; }

    // Rebuilds the cards from the recent lists and the cache, and queues missing previews.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void removeModel(const QString& path);
    Q_INVOKABLE void removeProject(const QString& path);
    // Opens the folder holding `path` in the file manager.
    Q_INVOKABLE void showInFolder(const QString& path) const;

    static constexpr int kMaxModels = 30;

signals:
    void cardsChanged();
    // Emitted (for tests) when a worker job finished.
    void previewReady(const QString& path);

private:
    struct Job
    {
        QString path;
        bool project = false;
        qint64 size = 0;
        qint64 mtime = 0;
    };
    QVariantMap card(const QString& path, const QDateTime& used, bool project);
    QString cacheBase(const QString& path) const;
    void enqueue(Job job);
    void workerLoop(std::stop_token stop);
    void runJob(const Job& job) const;
    void pruneCache() const;

    SceneController* m_scene;
    QPointer<ProjectController> m_projectController;
    RecentList m_models;
    QVariantList m_projectCards;
    QVariantList m_modelCards;
    QString m_cacheDir;

    mutable std::mutex m_mutex;
    std::condition_variable_any m_cv;
    std::deque<Job> m_queue;
    QStringList m_queued; // paths queued or running
    std::jthread m_worker;
};
