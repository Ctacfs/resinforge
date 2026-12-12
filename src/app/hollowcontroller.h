#pragma once

// Hollow mode (QML singleton `Hollow`, openspec "hollowing"): the selected model's Hollow switch and wall,
// drain holes (place, select, drag along the surface, remove, Apply to selected), E channels, hole display
// and the automatic closed-cavity ("trapped resin") check on a coarse slice. Created in main(); not
// default-constructible so QML uses this instance.

#include "resintinker/core/hollow.hpp"
#include "resintinker/core/markers.hpp"
#include "resintinker/core/mesh.hpp"
#include "resintinker/core/scene.hpp"

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

class QQmlEngine;
class QJSEngine;
class Preferences;
class SceneController;
class SupportController;

class HollowController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Hollow)
    QML_SINGLETON

    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool hasTarget READ hasTarget NOTIFY targetChanged)
    Q_PROPERTY(QString targetName READ targetName NOTIFY targetChanged)
    Q_PROPERTY(bool hollowEnabled READ hollowEnabled NOTIFY targetChanged)
    Q_PROPERTY(double wall READ wall NOTIFY targetChanged)
    Q_PROPERTY(int holeCount READ holeCount NOTIFY targetChanged)
    Q_PROPERTY(bool infillEnabled READ infillEnabled NOTIFY targetChanged)
    Q_PROPERTY(double infillCell READ infillCell NOTIFY targetChanged)
    Q_PROPERTY(double infillStrut READ infillStrut NOTIFY targetChanged)
    Q_PROPERTY(bool infillBraces READ infillBraces NOTIFY targetChanged)
    Q_PROPERTY(double infillShare READ infillShare NOTIFY targetChanged) // estimate, 0..1
    Q_PROPERTY(double holeDiameter READ holeDiameter WRITE setHoleDiameter NOTIFY newHoleChanged)
    Q_PROPERTY(double holeDepth READ holeDepth WRITE setHoleDepth NOTIFY newHoleChanged)
    Q_PROPERTY(bool holeThrough READ holeThrough WRITE setHoleThrough NOTIFY newHoleChanged)
    Q_PROPERTY(double holeOffset READ holeOffset WRITE setHoleOffset NOTIFY newHoleChanged)
    // Depth of the active hole: "Manual: 3.0 mm", "Through: 2.4 mm" or the not-found note; empty without one.
    Q_PROPERTY(QString activeDepth READ activeDepth NOTIFY depthInfoChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
    Q_PROPERTY(bool channelSelected READ channelSelected NOTIFY selectionChanged)
    Q_PROPERTY(bool growing READ growing NOTIFY toolChanged)
    Q_PROPERTY(bool adding READ adding WRITE setAdding NOTIFY toolChanged) // Add hole tool (else Select)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(bool checkEnabled READ checkEnabled NOTIFY trappedChanged)
    Q_PROPERTY(bool checking READ checking NOTIFY trappedChanged)
    Q_PROPERTY(bool checked READ checked NOTIFY trappedChanged)
    // The last result is shown (greyed) while a new one is computed.
    Q_PROPERTY(bool stale READ stale NOTIFY trappedChanged)
    Q_PROPERTY(QVariantList trapped READ trappedList NOTIFY trappedChanged) // {name, volume, x, y, z}

public:
    HollowController(SceneController* scene, SupportController* supports, Preferences* preferences,
                     QObject* parent = nullptr);
    ~HollowController() override;
    static HollowController* instance();
    static HollowController* create(QQmlEngine*, QJSEngine*);

    bool active() const { return m_active; }
    void setActive(bool active);
    bool hasTarget() const { return target() != nullptr; }
    QString targetName() const;
    bool hollowEnabled() const;
    double wall() const;
    bool infillEnabled() const { return infill().enabled; }
    double infillCell() const { return infill().cellMm; }
    double infillStrut() const { return infill().strutMm; }
    bool infillBraces() const { return infill().braces; }
    double infillShare() const;
    int holeCount() const;
    double holeDiameter() const { return m_diameter; }
    bool holeThrough() const { return m_through; }
    void setHoleThrough(bool on);
    double holeOffset() const { return m_offset; }
    void setHoleOffset(double mm);
    QString activeDepth() const;
    // The hole with its depth resolved (Through: up to the next inner surface; the model's BVH must be ready,
    // otherwise the Manual depth is used). `found` (optional): false when a Through hole found no surface.
    resintinker::core::DrainHole resolved(const resintinker::core::SceneObject& o,
                                         const resintinker::core::DrainHole& hole,
                                         const resintinker::core::Mat3d& linear, bool* found = nullptr) const;
    void setHoleDiameter(double mm);
    double holeDepth() const;
    void setHoleDepth(double mm);
    int selectedCount() const { return static_cast<int>(m_selection.size()); }
    bool channelSelected() const { return m_channel.has_value(); }
    bool growing() const { return m_growing; }
    bool adding() const { return m_adding; }
    void setAdding(bool on);
    Q_INVOKABLE void toggleAdding() { setAdding(!m_adding); }
    QString message() const { return m_message; }

    Q_INVOKABLE void setHollowEnabled(bool on);
    Q_INVOKABLE void setWall(double mm);
    Q_INVOKABLE void setInfillEnabled(bool on);
    Q_INVOKABLE void setInfillCell(double mm);
    Q_INVOKABLE void setInfillStrut(double mm);
    Q_INVOKABLE void setInfillBraces(bool on);
    // Offset slider: live changes on the selected holes form one undo step until offsetDragEnded().
    Q_INVOKABLE void dragOffset(double mm);
    Q_INVOKABLE void offsetDragEnded();
    Q_INVOKABLE int deleteSelected();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void cancel(); // Esc: drag, E, the Add hole tool, then the selection
    Q_INVOKABLE void startGrow();
    Q_INVOKABLE void stopGrow();

    // Viewport (world rays, Hollow mode).
    void click(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir, bool ctrl);
    // Cursor over the viewport (no button): preview of the hole (Add hole) or of the channel (E).
    void hover(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir);
    void leave();
    // The preview shown now, if any (tests).
    std::optional<resintinker::core::HoleCylinder> preview() const { return m_previewCylinder; }
    bool beginDrag(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir);
    void drag(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir);
    void endDrag(bool cancel);
    bool dragging() const { return m_drag.has_value(); }
    // Rotation handles of the selected holes (world; drawn and hit in screen space like the Free edit
    // handles).
    struct Handle
    {
        resintinker::core::Vec3d world;
        bool highlighted = false; // active or being dragged
        std::pair<resintinker::core::ObjectId, resintinker::core::HoleId> hole;
    };
    std::vector<Handle> handles() const;
    // Drag of handle `handle` (index into handles()): turns the hole about its contact point. `dir`: view
    // ray.
    bool beginRotate(int handle, resintinker::core::Vec3d dir);
    // Selected holes back along the surface normal (one undo step per model). Returns how many changed.
    Q_INVOKABLE int resetDirection();

    struct DisplayItem
    {
        resintinker::core::ObjectId owner = 0;
        std::shared_ptr<const resintinker::core::Mesh> mesh;
        enum Style { Normal, Selected, Active, Preview } style = Normal;
    };
    std::vector<DisplayItem> displayItems();
    using HoleRef = std::pair<resintinker::core::ObjectId, resintinker::core::HoleId>;
    std::vector<HoleRef> selection() const { return m_selection; }

    // Trapped resin check.
    bool checkEnabled() const;
    bool checking() const { return m_job != nullptr || m_debounce.isActive(); }
    bool checked() const { return m_checked; }
    QVariantList trappedList() const;
    const std::vector<resintinker::core::TrappedCavity>& trapped() const { return m_trapped; }
    bool stale() const { return !m_checked && !m_trapped.empty(); }
    // Marker positions with the models' current transforms (markers of removed or no longer hollowed models
    // are dropped).
    std::vector<resintinker::core::Vec3d> markerPositions() const;
    Q_INVOKABLE void focusTrapped(int index);
    Q_INVOKABLE void checkNow();
    static constexpr int kDebounceMs = 1000;

signals:
    void depthInfoChanged();
    void activeChanged();
    void targetChanged();
    void newHoleChanged();
    void selectionChanged();
    void toolChanged();
    void messageChanged();
    void geometryChanged();
    void trappedChanged();
    void focusRequested(QVector3D point);
    void holeAdded(bool ok); // tests
    void checkFinished();    // tests

private:
    struct Job;
    struct Drag
    {
        resintinker::core::ObjectId object = 0;
        resintinker::core::HoleId hole = 0;
        bool rotate = false;
        resintinker::core::Vec3d planePoint, planeNormal; // rotate: the handle's drag plane
    };
    struct Cache
    {
        const resintinker::core::HollowState* state = nullptr;
        resintinker::core::Mat3d linear;
        resintinker::core::Vec3d translation;
        std::vector<resintinker::core::HoleId> selected;
        resintinker::core::HoleId active = 0;
        bool pending = false; // a Through hole drawn with the Manual depth while the BVH was building
        std::shared_ptr<const resintinker::core::Mesh> normal, selectedMesh, activeMesh;
    };
    struct Pick
    {
        resintinker::core::ObjectId object = 0;
        resintinker::core::HoleId hole = 0;
        int channel = -1; // -1: the hole itself
        double t = 0;
    };

    const resintinker::core::SceneObject* target() const;
    std::optional<Pick> pickHole(resintinker::core::Vec3d origin, resintinker::core::Vec3d dir) const;
    void edit(resintinker::core::ObjectId id, resintinker::core::HollowState state, const std::string& key = {},
              bool gesture = false);
    // Puts a change of the panel's hole values on the selected holes (one undo step; `gesture`: merged into
    // the offset slider's step). Returns the number of changed holes.
    int applyToSelected(const std::function<void(resintinker::core::DrainHole&)>& change, bool gesture = false);
    void loadActiveHole(); // the panel shows the active hole's values
    void setSelection(std::vector<HoleRef> s);
    void setMessage(const QString& text);
    resintinker::core::InfillSettings infill() const; // the target's, or the defaults
    void editInfill(const std::function<void(resintinker::core::InfillSettings&)>& change);
    void onSceneChanged();
    void schedule();
    void startCheck();
    void cancelCheck();
    void finishCheck(Job* job, std::vector<resintinker::core::TrappedCavity> trapped);
    std::vector<double> checkKey() const;

    SceneController* m_scene;
    SupportController* m_supports;
    Preferences* m_preferences;
    bool m_active = false;
    bool m_growing = false;
    bool m_adding = false; // Add hole tool; Select otherwise (reset when the mode is left)
    // Hover preview: cylinder, its owner model and mesh (rebuilt only when the cylinder changes).
    std::optional<resintinker::core::HoleCylinder> m_previewCylinder;
    resintinker::core::ObjectId m_previewOwner = 0;
    std::shared_ptr<const resintinker::core::Mesh> m_previewMesh;
    std::optional<std::pair<resintinker::core::Vec3d, resintinker::core::Vec3d>> m_hoverRay;
    // The cylinder a click with this ray would add (hole or channel); off the model in E: a short channel
    // toward the ray (shown, not clickable). Sets `owner`.
    std::optional<resintinker::core::HoleCylinder> previewFor(resintinker::core::Vec3d origin,
                                                             resintinker::core::Vec3d dir,
                                                             resintinker::core::ObjectId& owner) const;
    void setPreview(std::optional<resintinker::core::HoleCylinder> c, resintinker::core::ObjectId owner);
    void refreshPreview();
    double m_diameter = 3.0;
    double m_depth = 3.0;
    bool m_depthEdited = false;
    bool m_through = false;
    double m_offset = 0.0;
    struct DepthEntry
    {
        const resintinker::core::Mesh* mesh = nullptr;
        resintinker::core::DrainHole hole;
        resintinker::core::Mat3d linear;
        std::optional<double> wall;
        resintinker::core::HoleDepth depth;
    };
    mutable std::vector<DepthEntry> m_depthCache;
    QString m_message;
    std::vector<HoleRef> m_selection; // last element is the active hole
    struct ChannelRef
    {
        resintinker::core::ObjectId object = 0;
        resintinker::core::HoleId hole = 0;
        int channel = 0;
    };
    std::optional<ChannelRef> m_channel;
    std::optional<Drag> m_drag;
    std::unordered_map<resintinker::core::ObjectId, Cache> m_display;

    QTimer m_debounce;
    std::shared_ptr<Job> m_job;
    std::vector<std::shared_ptr<Job>> m_retired;
    std::vector<double> m_resultKey;
    bool m_checked = false;
    std::vector<resintinker::core::TrappedCavity> m_trapped;
    std::vector<resintinker::core::AnchoredMarker> m_trappedAnchors; // per cavity
};
