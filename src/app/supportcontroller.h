#pragma once

#include "resinforge/core/bvh.hpp"
#include "resinforge/core/scene.hpp"
#include "resinforge/core/support.hpp"
#include "resinforge/settings/supportprofilestore.hpp"

#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

class QQmlEngine;
class QJSEngine;
class SceneController;

// Supports mode (QML singleton `Supports`): Place/Edit tools, the support kind (column/bridge), "model only"
// placement, the support selection, support profiles (on-the-fly edits, save, export/import), the plate-wide
// raft/lift settings and the support geometry shown in the viewport and sliced. See openspec "add-supports".
class SupportController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Supports)
    QML_SINGLETON

    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged) // "place" | "edit"
    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY toolChanged) // "column" | "bridge"
    Q_PROPERTY(bool modelOnly READ modelOnly WRITE setModelOnly NOTIFY toolChanged)
    Q_PROPERTY(bool bridgePending READ bridgePending NOTIFY toolChanged)
    Q_PROPERTY(bool moving READ moving NOTIFY toolChanged) // G move in progress
    Q_PROPERTY(bool preparing READ preparing NOTIFY preparingChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
    Q_PROPERTY(int supportCount READ supportCount NOTIFY countsChanged)
    Q_PROPERTY(int invalidCount READ invalidCount NOTIFY countsChanged)
    Q_PROPERTY(int changedModels READ changedModels NOTIFY countsChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    // Profiles.
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(QString currentId READ currentId NOTIFY currentChanged)
    Q_PROPERTY(bool currentBuiltin READ currentBuiltin NOTIFY currentChanged)
    Q_PROPERTY(QVariantList fields READ fields CONSTANT)
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)
    Q_PROPERTY(QStringList modifiedFields READ modifiedFields NOTIFY valuesChanged)
    Q_PROPERTY(QVariantMap fieldErrors READ fieldErrors NOTIFY valuesChanged)
    // Plate.
    Q_PROPERTY(bool raft READ raft NOTIFY plateChanged)
    Q_PROPERTY(bool raftMerged READ raftMerged NOTIFY plateChanged)
    Q_PROPERTY(double raftThickness READ raftThickness NOTIFY plateChanged)
    Q_PROPERTY(double raftMargin READ raftMargin NOTIFY plateChanged)
    Q_PROPERTY(double raftChamfer READ raftChamfer NOTIFY plateChanged)
    Q_PROPERTY(double lift READ lift NOTIFY plateChanged)

public:
    SupportController(const QString& profileDirectory, SceneController* scene, QObject* parent = nullptr);
    ~SupportController() override;
    static SupportController* instance();
    static SupportController* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    bool active() const { return m_active; }
    void setActive(bool active);
    QString tool() const { return m_editTool ? QStringLiteral("edit") : QStringLiteral("place"); }
    void setTool(const QString& tool);
    QString kind() const;
    void setKind(const QString& kind);
    bool modelOnly() const { return m_modelOnly; }
    void setModelOnly(bool on);
    bool bridgePending() const { return m_pending.has_value(); }
    bool preparing() const { return m_preparing > 0; }
    int selectedCount() const { return static_cast<int>(m_selection.size()); }
    int supportCount() const;
    int invalidCount() const { return static_cast<int>(m_invalidCount); }
    int changedModels() const;
    QString message() const { return m_message; }

    QVariantList profiles() const;
    QString currentId() const { return m_currentId; }
    bool currentBuiltin() const;
    QVariantList fields() const;
    QVariantMap values() const;
    QStringList modifiedFields() const;
    QVariantMap fieldErrors() const;
    const resinforge::core::SupportParams& effective() const { return m_effective.params; }

    bool raft() const;
    bool raftMerged() const;
    double raftThickness() const;
    double raftMargin() const;
    double raftChamfer() const;
    double lift() const;

    Q_INVOKABLE void toggleTool() { setTool(m_editTool ? QStringLiteral("place") : QStringLiteral("edit")); }
    Q_INVOKABLE void cancel(); // Esc: pending bridge point, then the selection
    Q_INVOKABLE int deleteSelected();
    Q_INVOKABLE void clearSelection();
    // Removes all supports of the selected models (all models without a selection).
    Q_INVOKABLE void clearSupports();
    Q_INVOKABLE void selectProfile(const QString& id);
    Q_INVOKABLE bool setField(const QString& key, double value);
    Q_INVOKABLE void resetEdits();
    Q_INVOKABLE QVariantMap saveProfile();
    Q_INVOKABLE QVariantMap saveProfileAs(const QString& name);
    Q_INVOKABLE QVariantMap removeProfile();
    Q_INVOKABLE QVariantMap exportProfile(const QUrl& file) const;
    Q_INVOKABLE QVariantMap importProfiles(const QList<QUrl>& files);
    Q_INVOKABLE void setRaft(bool on);
    Q_INVOKABLE void setRaftMerged(bool merged);
    Q_INVOKABLE void setPlateValue(const QString& key, double value);
    Q_INVOKABLE void clearMessage() { setMessage({}); }

    // G move of the selected supports (follows hover rays; click/Enter confirms, Esc/right button cancels).
    Q_INVOKABLE void startMove();
    Q_INVOKABLE void confirmMove();
    Q_INVOKABLE void cancelMove();
    bool moving() const { return m_move.has_value(); }
    // Current profile values onto the selected supports (one undo step). Returns how many changed.
    Q_INVOKABLE int applyToSelected();

    // Tip drag in the Edit tool: begin returns true when the press is on a tip end of a selected support.
    bool beginTipDrag(resinforge::core::Vec3d origin, resinforge::core::Vec3d dir);
    void dragTip(resinforge::core::Vec3d origin, resinforge::core::Vec3d dir);
    void endTipDrag(bool cancel);
    bool tipDragging() const { return m_tipDrag.has_value(); }

    // Viewport (world rays, Supports mode).
    void click(resinforge::core::Vec3d origin, resinforge::core::Vec3d dir, bool ctrl);
    void hover(resinforge::core::Vec3d origin, resinforge::core::Vec3d dir);
    void leave();

    struct DisplayItem
    {
        resinforge::core::ObjectId owner = 0;
        std::shared_ptr<const resinforge::core::Mesh> mesh;
        enum Style { Normal, Selected, Invalid, Ghost } style = Normal;
        enum Part { Tips, Stems, Raft } part = Tips; // view category (the ghost ignores view settings)
    };
    // Support meshes to draw (empty while BVHs are being prepared).
    std::vector<DisplayItem> displayItems();
    // Valid supports and rafts of all models for slicing (builds missing BVHs synchronously).
    std::vector<std::shared_ptr<const resinforge::core::Mesh>> sliceMeshes();
    resinforge::core::BvhCache& bvhs() { return m_bvhs; }
    std::vector<std::pair<resinforge::core::ObjectId, resinforge::core::SupportId>> selection() const
    {
        return m_selection;
    }

signals:
    void activeChanged();
    void toolChanged();
    void preparingChanged();
    void selectionChanged();
    void countsChanged();
    void messageChanged();
    void profilesChanged();
    void currentChanged();
    void valuesChanged();
    void plateChanged();
    // Support meshes changed (viewport redraws).
    void geometryChanged();
    // A support was added (tests).
    void supportAdded(bool ok);

private:
    struct Cache
    {
        std::shared_ptr<const resinforge::core::SupportSet> supports;
        resinforge::core::Placement placement;
        resinforge::core::SupportPlate plate;
        std::vector<resinforge::core::SupportId> selected;
        std::size_t othersKey = 0;
        bool valid = false;
        std::shared_ptr<const resinforge::core::Mesh> tips, stems, raft, selectedTips, selectedStems, invalid;
        std::vector<resinforge::core::BuiltSupport> built;
        std::size_t invalidCount = 0;
    };
    // Placed objects with BVHs; nullopt (and a background build started) while some BVH is missing.
    std::optional<std::vector<resinforge::core::PlacedObject>> placed(bool block = false);
    void prepare();
    const Cache* geometry(const resinforge::core::SceneObject& o,
                          const std::vector<resinforge::core::PlacedObject>& all, bool withSelection);
    std::size_t othersKey() const;
    std::optional<std::pair<resinforge::core::ObjectId, resinforge::core::SupportPick>>
    pickAny(resinforge::core::Vec3d origin, resinforge::core::Vec3d dir);
    void onSceneChanged();
    void setMessage(const QString& text);
    void setSelection(std::vector<std::pair<resinforge::core::ObjectId, resinforge::core::SupportId>> s);
    void loadProfile(const QString& id);
    void refreshCounts();

    SceneController* m_scene;
    resinforge::settings::SupportProfileStore m_store;
    resinforge::core::BvhCache m_bvhs;
    bool m_active = false;
    bool m_editTool = false;
    bool m_bridge = false;
    bool m_modelOnly = false;
    int m_preparing = 0;
    QString m_message;
    struct Pending
    {
        resinforge::core::ObjectId object = 0;
        resinforge::core::SupportTip tip;
    };
    std::optional<Pending> m_pending;
    struct TipDrag
    {
        resinforge::core::ObjectId object = 0;
        resinforge::core::Support start;
        bool endB = false;
    };
    std::optional<TipDrag> m_tipDrag;
    struct Move
    {
        std::vector<std::pair<resinforge::core::ObjectId, resinforge::core::Support>> start;
        resinforge::core::Vec3d startPoint, planePoint, planeNormal;
        bool onSurface = false;
    };
    std::optional<Move> m_move;
    resinforge::core::Vec3d m_hoverOrigin, m_hoverDir{0, 0, -1};
    bool m_hasHover = false;
    void updateMove(resinforge::core::Vec3d origin, resinforge::core::Vec3d dir);
    std::optional<resinforge::core::Vec3d> movePoint(const std::vector<resinforge::core::PlacedObject>& all,
                                                     resinforge::core::Vec3d origin,
                                                     resinforge::core::Vec3d dir, bool onSurface,
                                                     resinforge::core::Vec3d planePoint,
                                                     resinforge::core::Vec3d planeNormal) const;
    std::vector<std::pair<resinforge::core::ObjectId, resinforge::core::SupportId>> m_selection;
    std::unordered_map<resinforge::core::ObjectId, Cache> m_display;
    std::unordered_map<resinforge::core::ObjectId, Cache> m_slice;
    std::shared_ptr<const resinforge::core::Mesh> m_ghost;
    std::size_t m_invalidCount = 0;
    QString m_currentId;
    resinforge::core::SupportProfile m_stored;
    resinforge::core::SupportProfile m_effective;
};
