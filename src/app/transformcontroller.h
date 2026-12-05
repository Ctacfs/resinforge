#pragma once

#include "resinforge/core/history.hpp"
#include "resinforge/core/mesh.hpp"
#include "resinforge/core/placement.hpp"

#include <QMatrix4x4>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <memory>

class QQmlEngine;
class QJSEngine;

// Placement of the current model (QML singleton `Transform`): field values for the Transform
// panel, actions, undo/redo and the build volume check. All work happens on the GUI thread; the
// only non-trivial cost is transformedBounds() (a few ms for millions of triangles), cached per
// linear part so pure moves are free. See openspec design "add-transforms".
class TransformController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Transform)
    QML_SINGLETON

    Q_PROPERTY(bool hasModel READ hasModel NOTIFY modelChanged)
    Q_PROPERTY(double posX READ posX NOTIFY placementChanged)
    Q_PROPERTY(double posY READ posY NOTIFY placementChanged)
    Q_PROPERTY(double posZ READ posZ NOTIFY placementChanged)
    Q_PROPERTY(bool keepOnPlate READ keepOnPlate NOTIFY placementChanged)
    Q_PROPERTY(double rotX READ rotX NOTIFY placementChanged)
    Q_PROPERTY(double rotY READ rotY NOTIFY placementChanged)
    Q_PROPERTY(double rotZ READ rotZ NOTIFY placementChanged)
    Q_PROPERTY(double scaleX READ scaleX NOTIFY placementChanged)
    Q_PROPERTY(double scaleY READ scaleY NOTIFY placementChanged)
    Q_PROPERTY(double scaleZ READ scaleZ NOTIFY placementChanged)
    Q_PROPERTY(double sizeX READ sizeX NOTIFY placementChanged)
    Q_PROPERTY(double sizeY READ sizeY NOTIFY placementChanged)
    Q_PROPERTY(double sizeZ READ sizeZ NOTIFY placementChanged)
    // 0 = mm, 1 = cm, 2 = inch
    Q_PROPERTY(int unit READ unit NOTIFY placementChanged)
    Q_PROPERTY(bool canApply READ canApply NOTIFY placementChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY placementChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY placementChanged)
    Q_PROPERTY(bool outOfVolume READ outOfVolume NOTIFY placementChanged)
    // Empty when the model fits; otherwise names the exceeded directions.
    Q_PROPERTY(QString volumeWarning READ volumeWarning NOTIFY placementChanged)
    Q_PROPERTY(bool inchHintVisible READ inchHintVisible NOTIFY inchHintVisibleChanged)
    // UI state (not part of the undo history).
    Q_PROPERTY(bool proportional READ proportional WRITE setProportional NOTIFY proportionalChanged)
    Q_PROPERTY(double rotationStep READ rotationStep WRITE setRotationStep NOTIFY rotationStepChanged)

public:
    explicit TransformController(resinforge::core::BuildVolume volume, QObject* parent = nullptr);
    ~TransformController() override;

    static TransformController* instance();
    static TransformController* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    // Starts editing a newly loaded model (resets placement and history).
    void setModel(std::shared_ptr<const resinforge::core::Mesh> mesh, resinforge::core::ModelUnit unit);

    bool hasModel() const { return m_mesh != nullptr; }
    const resinforge::core::Placement& placement() const { return m_history.current(); }
    // World transform of the model and its world-space bounds.
    QMatrix4x4 modelMatrix() const;
    const resinforge::core::Boundsd& worldBounds() const { return m_world.bounds; }

    double posX() const { return placement().position.x; }
    double posY() const { return placement().position.y; }
    double posZ() const { return placement().effectiveElevation(); }
    bool keepOnPlate() const { return placement().keepOnPlate; }
    double rotX() const { return placement().rotationDeg.x; }
    double rotY() const { return placement().rotationDeg.y; }
    double rotZ() const { return placement().rotationDeg.z; }
    double scaleX() const { return placement().scale.x * 100.0; }
    double scaleY() const { return placement().scale.y * 100.0; }
    double scaleZ() const { return placement().scale.z * 100.0; }
    double sizeX() const { return worldSize(0); }
    double sizeY() const { return worldSize(1); }
    double sizeZ() const { return worldSize(2); }
    int unit() const { return static_cast<int>(placement().unit); }
    bool canApply() const { return hasModel() && placement().hasDelta(); }
    bool canUndo() const { return m_history.canUndo(); }
    bool canRedo() const { return m_history.canRedo(); }
    bool outOfVolume() const { return m_violations != resinforge::core::kInsideVolume; }
    QString volumeWarning() const;
    bool inchHintVisible() const { return m_inchHint; }
    bool proportional() const { return m_proportional; }
    void setProportional(bool v);
    double rotationStep() const { return m_rotationStep; }
    void setRotationStep(double v);

    // Axis: 0 = X, 1 = Y, 2 = Z.
    Q_INVOKABLE void setPosition(int axis, double mm);
    Q_INVOKABLE void center();
    Q_INVOKABLE void dropToPlate();
    Q_INVOKABLE void setKeepOnPlate(bool keep);
    Q_INVOKABLE void setRotation(int axis, double degrees);
    // sign: +1 or -1; rotates by rotationStep around the plate axis.
    Q_INVOKABLE void rotateStep(int axis, int sign);
    Q_INVOKABLE void setScalePercent(int axis, double percent);
    Q_INVOKABLE void setSize(int axis, double mm);
    Q_INVOKABLE void setUnit(int unit);
    Q_INVOKABLE void apply();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void acceptInchHint();
    Q_INVOKABLE void dismissInchHint();

signals:
    void modelChanged();
    void placementChanged();
    void inchHintVisibleChanged();
    void proportionalChanged();
    void rotationStepChanged();

private:
    // Records `next` (clamped) in the history and updates derived state.
    void commit(resinforge::core::Placement next, const std::string& mergeKey = {});
    void recompute();
    void setInchHint(bool visible);
    double worldSize(int axis) const;
    // Multiplies the scale so that axis `axis` gets factor `factor` relative to now; with the
    // proportional lock all axes get it, limited so that no axis leaves the valid range.
    void scaleBy(int axis, double factor, const std::string& mergeKey);

    resinforge::core::BuildVolume m_volume;
    std::shared_ptr<const resinforge::core::Mesh> m_mesh;
    resinforge::core::History<resinforge::core::Placement> m_history;
    resinforge::core::WorldTransform m_world;
    resinforge::core::Mat3d m_cachedLinear;
    resinforge::core::Boundsd m_cachedLinearBounds;
    unsigned m_violations = resinforge::core::kInsideVolume;
    bool m_inchHint = false;
    bool m_proportional = true;
    double m_rotationStep = 90.0;
};
