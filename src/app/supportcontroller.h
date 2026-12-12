#pragma once

#include "resintinker/core/bvh.hpp"
#include "resintinker/core/scene.hpp"
#include "resintinker/core/support.hpp"
#include "resintinker/settings/supportprofilestore.hpp"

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
    Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY toolChanged) // "place" | "edit" | "free"
    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY toolChanged) // "column" | "bridge"
    Q_PROPERTY(bool modelOnly READ modelOnly WRITE setModelOnly NOTIFY toolChanged)
    Q_PROPERTY(bool bridgePending READ bridgePending NOTIFY toolChanged)
    Q_PROPERTY(bool moving READ moving NOTIFY toolChanged)   // G move in progress
    Q_PROPERTY(bool growing READ growing NOTIFY toolChanged) // E: adding branches to the active support
    Q_PROPERTY(bool branchSelected READ branchSelected NOTIFY selectionChanged) // Free edit: a branch tip
    Q_PROPERTY(int steepCount READ steepCount NOTIFY countsChanged)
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
    enum class Tool { Place, Edit, Free };
    QString tool() const;
    Tool toolKind() const { return m_tool; }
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
    int steepCount() const { return static_cast<int>(m_steepCount); }
    bool growing() const { return m_growing; }
    bool branchSelected() const { return m_branch.has_value(); }
    // The active support: the last one selected or placed (0 ids when none).
    std::pair<resintinker::core::ObjectId, resintinker::core::SupportId> activeSupport() const
    {
        return m_selection.empty() ? std::pair<resintinker::core::ObjectId, resintinker::core::SupportId>{0, 0}
                                   : m_selection.back();
    }
    int changedModels() const;
    QString message() const { return m_message; }

    QVariantList profiles() const;
    QString currentId() const { return m_currentId; }
    bool currentBuiltin() const;
    QVariantList fields() const;
    QVariantMap values() const;
    QStringList modifiedFields() const;
    QVariantMap fieldErrors() const;
    const resintinker::core::SupportParams& effective() const { return m_effective.params; }

    bool raft() const;
    bool raftMerged() const;
    double raftThickness() const;
    double raftMargin() const;
    double raftChamfer() const;
    double lift() const;

    Q_INVOKABLE void toggleTool(); // Tab: Place -> Edit -> Free edit -> Place
    Q_INVOKABLE void cancel();     // Esc: drag/move/E/pending bridge point, then the selection
    // E: start adding branches to the active support (clicks add them; Esc, right button or a tool change
    // stop).
    Q_INVOKABLE void startGrow();
    Q_INVOKABLE void stopGrow();
    Q_INVOKABLE int deleteSelected();
    Q_INVOKABLE void clearSelection();
    // Removes all supports of the selected models (all models without a selection).
    Q_INVOKABLE void clearSupports();
    Q_INVOKABLE void selectProfile(const QString& id);
    // Selects every invalid (or, with `steep`, every steep) support of all models; returns the contact point of
    // the first one, or nothing when there is none.
    std::optional<resintinker::core::Vec3d> selectProblems(bool steep);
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

    // Part drags (one undo step each). Edit: a press on a tip of a selected support moves only that contact
    // point; on its trunk, the trunk (horizontally). Free edit: `handle` (index into handles()) moves a trunk
    // top or node along the trunk. Returns true when a drag started (otherwise the press navigates).
    bool beginTipDrag(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir, int handle = -1);
    void dragTip(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir);
    void endTipDrag(bool cancel);
    bool tipDragging() const { return m_tipDrag.has_value(); }

    // Viewport (world rays, Supports mode).
    void click(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir, bool ctrl);
    void hover(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir);
    void leave();

    // Free edit handles (world): trunk tops and nodes of the selected supports.
    struct Handle
    {
        resintinker::core::Vec3d world;
        bool trunkTop = false;
        bool highlighted = false; // dragged, or the node of the selected branch
    };
    std::vector<Handle> handles() const;

    struct DisplayItem
    {
        resintinker::core::ObjectId owner = 0;
        std::shared_ptr<const resintinker::core::Mesh> mesh;
        enum Style { Normal, Selected, Active, Steep, Invalid, Ghost } style = Normal;
        enum Part { Tips, Stems, Raft } part = Tips; // view category (the ghost ignores view settings)
    };
    // Support meshes to draw (empty while BVHs are being prepared).
    std::vector<DisplayItem> displayItems();
    // Valid supports and rafts of all models for slicing (builds missing BVHs synchronously).
    std::vector<std::shared_ptr<const resintinker::core::Mesh>> sliceMeshes();
    resintinker::core::BvhCache& bvhs() { return m_bvhs; }
    // Placed objects with BVHs; nullopt (and a background build started) while some BVH is missing.
    std::optional<std::vector<resintinker::core::PlacedObject>> placed(bool block = false);
    std::vector<std::pair<resintinker::core::ObjectId, resintinker::core::SupportId>> selection() const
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
    // Geometry per object in chunks of kChunk supports: an edit rebuilds only the chunks whose supports (or
    // selection) changed, and the GPU re-uploads only their meshes (openspec add-tree-supports, D2).
    static constexpr std::size_t kChunk = 64;
    struct Chunk
    {
        std::vector<resintinker::core::Support> supports;
        std::vector<resintinker::core::SupportId> selected;
        resintinker::core::SupportId active = 0;
        std::shared_ptr<const resintinker::core::Mesh> tips, stems, selectedTips, selectedStems, activeTips,
            activeStems, steep, invalid;
        std::vector<resintinker::core::BuiltSupport> built;
        std::size_t invalidCount = 0, steepCount = 0;
    };
    struct Cache
    {
        resintinker::core::Placement placement;
        resintinker::core::SupportPlate plate;
        std::size_t othersKey = 0;
        bool valid = false;
        std::vector<Chunk> chunks;
        std::shared_ptr<const resintinker::core::Mesh> raft;
        std::shared_ptr<const resintinker::core::Mesh> braces; // cross braces (depend on all chunks, like the raft)
        std::vector<resintinker::core::BuiltSupport> built;    // all chunks (picking)
        std::size_t invalidCount = 0, steepCount = 0;
    };
    void prepare();
    const Cache* geometry(const resintinker::core::SceneObject& o,
                          const std::vector<resintinker::core::PlacedObject>& all, bool withSelection);
    std::size_t othersKey() const;
    std::optional<std::pair<resintinker::core::ObjectId, resintinker::core::SupportPick>>
    pickAny(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir);
    void onSceneChanged();
    void setMessage(const QString& text);
    void setSelection(std::vector<std::pair<resintinker::core::ObjectId, resintinker::core::SupportId>> s);
    void loadProfile(const QString& id);
    void refreshCounts();

    SceneController* m_scene;
    resintinker::settings::SupportProfileStore m_store;
    resintinker::core::BvhCache m_bvhs;
    bool m_active = false;
    Tool m_tool = Tool::Place;
    bool m_growing = false;
    bool m_bridge = false;
    bool m_modelOnly = false;
    int m_preparing = 0;
    QString m_message;
    struct Pending
    {
        resintinker::core::ObjectId object = 0;
        resintinker::core::SupportTip tip;
    };
    std::optional<Pending> m_pending;
    struct TipDrag
    {
        enum Kind { Tip, Trunk, Node, TrunkTop } kind = Tip;
        resintinker::core::ObjectId object = 0;
        resintinker::core::Support start;
        int which = -1; // Tip: -1 tip a, -2 bridge tip b, else branch; Node: branch index
        resintinker::core::Vec3d startTrunkTop, startPoint; // world
    };
    struct BranchRef
    {
        resintinker::core::ObjectId object = 0;
        resintinker::core::SupportId support = 0;
        int branch = 0;
    };
    std::optional<BranchRef> m_branch; // Free edit: selected branch (X removes it)
    resintinker::core::BranchPlan planAt(const std::vector<resintinker::core::PlacedObject>& all,
                                        const resintinker::core::SurfaceHit& surface,
                                        resintinker::core::ObjectId* owner) const;
    void addBranchAt(const std::vector<resintinker::core::PlacedObject>& all,
                     const resintinker::core::SurfaceHit& surface);
    void updateGrowGhost(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir);
    // Handles in the order of handles(): (object, support, -1 trunk top | branch index).
    std::vector<std::tuple<resintinker::core::ObjectId, resintinker::core::SupportId, int>> handleRefs() const;
    const resintinker::core::BuiltSupport* builtOf(resintinker::core::ObjectId object,
                                                  resintinker::core::SupportId id) const;
    std::optional<TipDrag> m_tipDrag;
    struct Move
    {
        std::vector<std::pair<resintinker::core::ObjectId, resintinker::core::Support>> start;
        resintinker::core::Vec3d startPoint, planePoint, planeNormal;
        bool onSurface = false;
    };
    std::optional<Move> m_move;
    resintinker::core::Vec3d m_hoverOrigin, m_hoverDir{0, 0, -1};
    bool m_hasHover = false;
    void updateMove(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir);
    std::optional<resintinker::core::Vec3d> movePoint(const std::vector<resintinker::core::PlacedObject>& all,
                                                     resintinker::core::Vec3d origin,
                                                     resintinker::core::Vec3d dir, bool onSurface,
                                                     resintinker::core::Vec3d planePoint,
                                                     resintinker::core::Vec3d planeNormal) const;
    std::vector<std::pair<resintinker::core::ObjectId, resintinker::core::SupportId>> m_selection;
    std::unordered_map<resintinker::core::ObjectId, Cache> m_display;
    std::unordered_map<resintinker::core::ObjectId, Cache> m_slice;
    std::shared_ptr<const resintinker::core::Mesh> m_ghost;
    std::size_t m_invalidCount = 0;
    std::size_t m_steepCount = 0;
    QString m_currentId;
    resintinker::core::SupportProfile m_stored;
    resintinker::core::SupportProfile m_effective;
};
