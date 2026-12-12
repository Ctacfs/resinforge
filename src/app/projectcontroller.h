#pragma once

#include "recentlist.h"
#include "resintinker/core/printer.hpp"
#include "resintinker/core/resin.hpp"
#include "resintinker/project/project.hpp"
#include "scenecontroller.h"

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <memory>
#include <stop_token>
#include <thread>
#include <vector>

class QLockFile;
class QQmlEngine;
class QJSEngine;
class PrinterController;
class ResinController;
class SliceController;
class ViewportItem;

// Project files (QML singleton `Project`): new/open/save/save as/bundle in the background, the
// "modified" state, recent projects, missing/changed linked models, printer/resin snapshots with checksum
// warnings, and crash recovery. See openspec change "add-project-files".
class ProjectController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Project)
    QML_SINGLETON

    Q_PROPERTY(QString filePath READ filePath NOTIFY fileChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY fileChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY modifiedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString busyText READ busyText NOTIFY busyChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QStringList recentProjects READ recentProjects NOTIFY recentChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(bool messageError READ messageError NOTIFY messageChanged)
    Q_PROPERTY(bool recoveryAvailable READ recoveryAvailable NOTIFY recoveryChanged)
    Q_PROPERTY(QString recoveryInfo READ recoveryInfo NOTIFY recoveryChanged)
    // [{kind: "printer"|"resin", name, missing, diffs: [{field, project, local}]}]
    Q_PROPERTY(QVariantList profileWarnings READ profileWarnings NOTIFY profileWarningsChanged)
    Q_PROPERTY(QObject* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)

public:
    ProjectController(SceneController* scene, PrinterController* printers, ResinController* resins,
                      const QString& recoveryDir, QObject* parent = nullptr);
    ~ProjectController() override;

    static ProjectController* instance();
    static ProjectController* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    QString filePath() const { return m_filePath; }
    QString displayName() const;
    bool modified() const { return m_modified; }
    bool busy() const { return m_job != nullptr && !m_job->background; }
    QString busyText() const { return busy() ? m_job->text : QString(); }
    double progress() const { return m_progress; }
    QStringList recentProjects() const;
    // Every remembered project with the time of last use (Home screen), most recent first.
    const std::vector<RecentList::Entry>& recentEntries() const { return m_recent.entries(); }
    // Removes a project from the recent list (the file is not touched).
    Q_INVOKABLE void removeRecent(const QString& path);
    QString message() const { return m_message; }
    bool messageError() const { return m_messageError; }
    bool recoveryAvailable() const { return m_recoveryAvailable; }
    QString recoveryInfo() const { return m_recoveryInfo; }
    QVariantList profileWarnings() const { return m_profileWarnings; }
    QObject* viewport() const;
    void setViewport(QObject* viewport);
    // The slice result's print time and layer count go into the project summary when current.
    void setSlicing(SliceController* slicing) { m_slicing = slicing; }
    QString recoveryFile() const;

    Q_INVOKABLE static bool isProjectFile(const QUrl& url);
    Q_INVOKABLE QString suggestedFileName() const;
    // Callers ask about unsaved changes first (QML dialogs).
    Q_INVOKABLE void newProject();
    Q_INVOKABLE void open(const QUrl& url);
    // False when the project has no file yet (the caller asks for one and calls saveAs).
    Q_INVOKABLE bool save();
    Q_INVOKABLE void saveAs(const QUrl& url);
    // Writes a self-contained copy (every model embedded); the open project keeps its file and state.
    Q_INVOKABLE void saveBundle(const QUrl& url);
    Q_INVOKABLE void cancel();
    // Model list rows.
    Q_INVOKABLE void setEmbedded(int row, bool embedded);
    Q_INVOKABLE void locate(int row, const QUrl& file);
    Q_INVOKABLE void useProjectProfiles();
    Q_INVOKABLE void keepLocalProfiles();
    Q_INVOKABLE void restoreRecovery();
    Q_INVOKABLE void discardRecovery();
    Q_INVOKABLE void clearMessage();

    // Tests: writes a recovery copy now (if there are changes).
    void writeRecoveryNow();

signals:
    void fileChanged();
    void modifiedChanged();
    void busyChanged();
    void progressChanged();
    void recentChanged();
    void messageChanged();
    void recoveryChanged();
    void profileWarningsChanged();
    void viewportChanged();
    void saved(bool ok, const QString& path);
    void opened(bool ok, const QString& path);
    void recoveryWritten(bool ok);

private:
    enum class Kind { Save, Bundle, Recovery, Open, OpenRecovery };
    struct Job
    {
        Kind kind = Kind::Save;
        QString text;
        bool background = false; // recovery copies: no busy indicator
        std::stop_source stop;
        std::atomic<qint64> done{0};
        qint64 total = 0;
        std::atomic<bool> finished{false};
        std::jthread thread;
    };
    struct SaveSnapshot;
    struct SaveResult;
    struct OpenResult;

    std::shared_ptr<SaveSnapshot> snapshot(const QString& path, Kind kind);
    void startSave(const QString& path, Kind kind);
    void startOpen(const QString& path, Kind kind);
    void finishSave(Job* job, const std::shared_ptr<SaveResult>& result);
    void finishOpen(Job* job, const std::shared_ptr<OpenResult>& result);
    void retireJob();
    void setBusy(std::shared_ptr<Job> job);
    void markSaved();
    void updateModified();
    void restoreProfiles(const resintinker::project::ProjectDoc& doc);
    void applyResinValues(const resintinker::core::ResinProfile& values);
    void setMessage(const QString& text, bool error);
    void addRecent(const QString& path);
    void restartAutosave();
    void removeRecoveryFile();
    void setFilePath(const QString& path);

    SceneController* m_scene;
    PrinterController* m_printers;
    ResinController* m_resins;
    QPointer<ViewportItem> m_viewport;
    SliceController* m_slicing = nullptr;

    QString m_filePath;
    bool m_modified = false;
    bool m_forceModified = false; // restored from a recovery copy
    resintinker::core::SceneState m_savedState;
    std::size_t m_savedMissing = 0;
    QString m_savedPrinter;
    QString m_savedResin; // checksum of the effective values

    std::shared_ptr<Job> m_job;
    std::vector<std::shared_ptr<Job>> m_retired;
    QTimer m_progressTimer;
    double m_progress = 0;
    RecentList m_recent;
    QString m_message;
    bool m_messageError = false;

    // Profile snapshot waiting for the user's choice.
    QVariantList m_profileWarnings;
    std::optional<resintinker::core::PrinterProfile> m_projectPrinter;
    QString m_projectPrinterId;
    std::optional<resintinker::core::ResinProfile> m_projectResin;
    QString m_projectResinId;

    // Crash recovery.
    QString m_recoveryDir;
    std::unique_ptr<QLockFile> m_lock;
    bool m_recoveryEnabled = false;
    bool m_recoveryAvailable = false;
    QString m_recoveryInfo;
    QTimer m_autosave;
    quint64 m_changeCounter = 0;
    quint64 m_recoveryCounter = 0;
};
