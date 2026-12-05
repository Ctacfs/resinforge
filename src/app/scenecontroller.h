#pragma once

#include "resinforge/core/mesh.hpp"
#include "resinforge/core/result.hpp"
#include "resinforge/core/scene.hpp"

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QMatrix4x4>
#include <QObject>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;
class SceneController;

QMatrix4x4 toQMatrix(const resinforge::core::WorldTransform& w);

// Rows of the model list (left panel).
class ModelListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ANONYMOUS

public:
    enum Role { NameRole = Qt::UserRole + 1, TrianglesRole, OutOfVolumeRole, SelectedRole, ObjectIdRole };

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
    explicit SceneController(resinforge::core::BuildVolume volume, QObject* parent = nullptr);
    // The current printer changed: re-evaluates the volume check (models stay where they are).
    void setBuildVolume(resinforge::core::BuildVolume volume);
    ~SceneController() override;

    static SceneController* instance();
    static SceneController* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    resinforge::core::Scene& scene() { return m_scene; }
    const resinforge::core::Scene& scene() const { return m_scene; }

    int count() const { return static_cast<int>(m_scene.objects().size()); }
    int loadingCount() const { return m_loadingCount; }
    bool canUndo() const { return m_scene.canUndo(); }
    bool canRedo() const { return m_scene.canRedo(); }
    int selectionCount() const { return static_cast<int>(m_scene.selection().size()); }
    QString title() const;
    ModelListModel* models() { return &m_list; }
    bool inchHintVisible() const { return m_inchHintId != 0; }
    QString inchHintText() const;

    // The single selected object, or 0.
    resinforge::core::ObjectId singleSelection() const;
    // World transform of an object (bounds cached).
    resinforge::core::WorldTransform worldTransform(const resinforge::core::SceneObject& object);
    unsigned violations(const resinforge::core::SceneObject& object);
    // Union of the world bounds of the given objects (all objects when `ids` is empty).
    resinforge::core::Boundsd boundsOf(const std::vector<resinforge::core::ObjectId>& ids);
    // Placement change from the Transform panel (one history step, merged by key).
    void setPlacement(resinforge::core::ObjectId id, const resinforge::core::Placement& placement,
                      const std::string& mergeKey, bool gesture = false);
    void endGesture(resinforge::core::ObjectId id, const std::string& key);
    void cancelGesture(resinforge::core::ObjectId id, const std::string& key);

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
    void selectObject(resinforge::core::ObjectId id, Qt::KeyboardModifiers modifiers);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void acceptInchHint();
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

private:
    void onLoaded(const QString& fileName, resinforge::core::Result<resinforge::core::Mesh> result, qint64 startNs);
    void sceneChanged(bool structure);
    void setInchHint(resinforge::core::ObjectId id);
    double spacing() const;

    resinforge::core::Scene m_scene;
    ModelListModel m_list;
    int m_loadingCount = 0;
    QElapsedTimer m_clock;
    int m_anchorRow = -1;
    resinforge::core::ObjectId m_inchHintId = 0;
    resinforge::core::Placement m_inchHintPlacement;
};
