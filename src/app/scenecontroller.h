#pragma once

#include "resintinker/core/mesh.hpp"
#include "resintinker/core/result.hpp"
#include "resintinker/core/scene.hpp"
#include "resintinker/project/project.hpp"

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QMatrix4x4>
#include <QObject>
#include <QUrl>
#include <QtQml/qqmlregistration.h>
#include <set>

class QQmlEngine;
class QJSEngine;
class SceneController;

QMatrix4x4 toQMatrix(const resintinker::core::WorldTransform& w);

// Rows of the model list (left panel).
class ModelListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ANONYMOUS

public:
    enum Role {
        NameRole = Qt::UserRole + 1,
        TrianglesRole,
        OutOfVolumeRole,
        SelectedRole,
        ObjectIdRole,
        MissingRole,  // a project model whose linked file was not found (row after the scene objects)
        ChangedRole,  // the linked file changed since the project was saved
        EmbeddedRole, // stored inside the project file
        LinkedRole,   // has a source file it can be linked to
        SupportCountRole,
        SupportsChangedRole, // tilted or scaled after the supports were placed
        HollowedRole         // Hollow on
    };

    explicit ModelListModel(SceneController* scene);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Called by the controller after the scene changed.
    void refresh(bool structureChanged);

private:
    SceneController* m_scene;
    int m_rows = 0;
};

// A model of an opened project whose linked file was not found: kept (with its placement) until located,
// removed or the project is closed; saved back unchanged.
struct MissingModel
{
    QString name;
    resintinker::core::Placement placement;
    resintinker::project::SourceRecord source;
    std::shared_ptr<const resintinker::core::SupportSet> supports;
    std::shared_ptr<const resintinker::core::HollowState> hollow;
};

// A loaded model file: the mesh (vertices centered once) and where it came from.
struct LoadedModel
{
    resintinker::core::Result<resintinker::core::Mesh> mesh = resintinker::core::Error{"not loaded"};
    std::shared_ptr<const resintinker::core::ModelSource> source;
};
// Reads, hashes and parses a model file (any thread). `embeddedBytes` keeps the bytes in the source.
LoadedModel loadModelFile(const QString& path, bool embed);
LoadedModel loadModelBytes(std::vector<char> bytes, const QString& path, const QString& extension,
                           bool embed);

// The models on the plate (QML singleton `Scene`): loading, list, selection, delete, duplicate,
// arrange, scene-wide undo/redo and the inch hint. GUI thread only. See openspec design
// "add-multiple-models" (D5).
class SceneController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Scene)
    QML_SINGLETON

    Q_PROPERTY(int count READ count NOTIFY objectsChanged)
    Q_PROPERTY(int loadingCount READ loadingCount NOTIFY loadingCountChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY objectsChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY objectsChanged)
    Q_PROPERTY(int selectionCount READ selectionCount NOTIFY selectionChanged)
    Q_PROPERTY(QString title READ title NOTIFY objectsChanged)
    Q_PROPERTY(ModelListModel* models READ models CONSTANT)
    Q_PROPERTY(bool inchHintVisible READ inchHintVisible NOTIFY inchHintChanged)
    Q_PROPERTY(QString inchHintText READ inchHintText NOTIFY inchHintChanged)

public:
    explicit SceneController(resintinker::core::BuildVolume volume, QObject* parent = nullptr);
    // The current printer changed: re-evaluates the volume check (models stay where they are).
    void setBuildVolume(resintinker::core::BuildVolume volume);
    ~SceneController() override;

    static SceneController* instance();
    static SceneController* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    resintinker::core::Scene& scene() { return m_scene; }
    const resintinker::core::Scene& scene() const { return m_scene; }

    int count() const { return static_cast<int>(m_scene.objects().size() + m_missing.size()); }
    int loadingCount() const { return m_loadingCount; }
    bool canUndo() const { return m_scene.canUndo(); }
    bool canRedo() const { return m_scene.canRedo(); }
    int selectionCount() const { return static_cast<int>(m_scene.selection().size()); }
    QString title() const;
    ModelListModel* models() { return &m_list; }
    bool inchHintVisible() const { return m_inchHintId != 0; }
    QString inchHintText() const;

    // The single selected object, or 0.
    resintinker::core::ObjectId singleSelection() const;
    // World transform of an object (bounds cached).
    resintinker::core::WorldTransform worldTransform(const resintinker::core::SceneObject& object);
    unsigned violations(const resintinker::core::SceneObject& object);
    // Union of the world bounds of the given objects (all objects when `ids` is empty).
    resintinker::core::Boundsd boundsOf(const std::vector<resintinker::core::ObjectId>& ids);
    // Placement change from the Transform panel (one history step, merged by key).
    void setPlacement(resintinker::core::ObjectId id, const resintinker::core::Placement& placement,
                      const std::string& mergeKey, bool gesture = false);
    void endGesture(resintinker::core::ObjectId id, const std::string& key);
    void cancelGesture(resintinker::core::ObjectId id, const std::string& key);

    // Files are loaded in parallel in the background and added as they finish.
    Q_INVOKABLE void addFiles(const QList<QUrl>& urls);
    Q_INVOKABLE void addFile(const QUrl& url) { addFiles({url}); }
    Q_INVOKABLE void removeAt(int row);
    Q_INVOKABLE void removeSelected();
    Q_INVOKABLE void clear();
    Q_INVOKABLE void duplicateSelected();
    Q_INVOKABLE void arrange();
    // modifiers: Qt::KeyboardModifiers (Ctrl toggles, Shift selects a range in the list).
    Q_INVOKABLE void selectRow(int row, int modifiers);
    // From the viewport: 0 means empty space.
    void selectObject(resintinker::core::ObjectId id, Qt::KeyboardModifiers modifiers);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void acceptInchHint();
    // Rows of the model list.
    bool isMissingRow(int row) const;
    const resintinker::core::SceneObject* objectAtRow(int row) const;

    // Project support.
    const std::vector<MissingModel>& missing() const { return m_missing; }
    // Replaces everything (project opened / new project).
    void replaceAll(std::vector<resintinker::core::SceneObject> objects, std::vector<MissingModel> missing,
                    std::set<const resintinker::core::ModelSource*> changed,
                    resintinker::core::SupportPlate plate = {});
    bool isChanged(const resintinker::core::ModelSource* source) const { return m_changed.contains(source); }
    // Turns a missing row into a model loaded from `model` (keeps its placement).
    void resolveMissing(int row, LoadedModel model);
    void replaceSource(const resintinker::core::ModelSource* from,
                       std::shared_ptr<const resintinker::core::ModelSource> to);
    // Supports changed the scene through scene() (SupportController): refresh the list and notify.
    void supportsEdited() { sceneChanged(false); }
signals:
    void missingChanged();

public:
    Q_INVOKABLE void dismissInchHint();

signals:
    // Objects were added/removed or placements changed.
    void objectsChanged();
    void selectionChanged();
    void loadingCountChanged();
    void inchHintChanged();
    void loadFailed(const QString& message);
    // A model was added on an empty plate (the camera should frame it).
    void firstModelAdded();
    // A file finished loading and was added; `ms` is the time since the load was requested.
    void modelLoaded(double ms);
    // A model file from disk was added to the plate (Open, drop, Home, command line; not through a project).
    void fileAdded(const QString& path);

private:
    void onLoaded(const QString& path, LoadedModel result, qint64 startNs);
    void sceneChanged(bool structure);
    void setInchHint(resintinker::core::ObjectId id);
    double spacing() const;

    resintinker::core::Scene m_scene;
    std::vector<MissingModel> m_missing;
    std::set<const resintinker::core::ModelSource*> m_changed;
    ModelListModel m_list;
    int m_loadingCount = 0;
    QElapsedTimer m_clock;
    int m_anchorRow = -1;
    resintinker::core::ObjectId m_inchHintId = 0;
    resintinker::core::Placement m_inchHintPlacement;
};
