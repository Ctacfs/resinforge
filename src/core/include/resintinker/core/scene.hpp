#pragma once

// The set of models on the plate: objects with ids, per-object placement, selection and a snapshot
// undo/redo history. See openspec design "add-multiple-models" (D1-D4). No Qt dependency.

#include "resintinker/core/history.hpp"
#include "resintinker/core/hollow.hpp"
#include "resintinker/core/layout.hpp"
#include "resintinker/core/mesh.hpp"
#include "resintinker/core/placement.hpp"
#include "resintinker/core/support.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace resintinker::core {

using ObjectId = std::uint64_t;

// Where a mesh came from (for project files). Shared by all objects using the same mesh.
struct ModelSource
{
    std::string path;   // absolute path of the file it was loaded from (empty when unknown)
    std::string sha256; // lowercase hex of the file bytes
    std::uint64_t size = 0;
    std::string extension; // lowercase, without the dot ("stl")
    // The original file bytes when the model is embedded in the project; null when linked to `path`.
    std::shared_ptr<const std::vector<char>> bytes;

    [[nodiscard]] bool embedded() const { return bytes != nullptr; }
    bool operator==(const ModelSource&) const = default;
};

struct SceneObject
{
    ObjectId id = 0;
    std::shared_ptr<const Mesh> mesh; // shared by duplicates
    std::string name;
    Placement placement;
    std::shared_ptr<const ModelSource> source; // shared like the mesh; may be null (generated meshes)
    std::shared_ptr<const SupportSet>
        supports; // null or empty: no supports; replaced (never mutated) on change
    std::shared_ptr<const HollowState>
        hollow; // null: solid, no drain holes; replaced (never mutated) on change

    [[nodiscard]] bool hollowed() const { return hollow && hollow->enabled; }
    bool operator==(const SceneObject& o) const
    {
        return id == o.id && mesh == o.mesh && name == o.name && placement == o.placement &&
               source == o.source && supports == o.supports && hollow == o.hollow;
    }
};

struct SceneState
{
    std::vector<SceneObject> objects;
    SupportPlate plate;
    bool operator==(const SceneState&) const = default;
};

// Caches the bounds of each object's mesh under its linear part, so moves need no vertex pass.
class BoundsCache
{
public:
    // Bounds of the object's mesh transformed by linearPart(placement) (no translation).
    const Boundsd& linearBounds(const SceneObject& object);
    // World bounds of the placed object.
    Boundsd worldBounds(const SceneObject& object);
    void copyEntry(ObjectId from, ObjectId to);
    // Number of transformedBounds() passes so far (for tests).
    std::size_t computations() const { return m_computations; }

private:
    struct Entry
    {
        const Mesh* mesh = nullptr;
        Mat3d linear;
        Boundsd bounds;
    };
    std::unordered_map<ObjectId, Entry> m_entries;
    std::size_t m_computations = 0;
};

class Scene
{
public:
    explicit Scene(BuildVolume volume);

    [[nodiscard]] const std::vector<SceneObject>& objects() const { return m_history.current().objects; }
    [[nodiscard]] const SceneObject* find(ObjectId id) const;
    [[nodiscard]] int indexOf(ObjectId id) const;
    [[nodiscard]] bool empty() const { return objects().empty(); }
    [[nodiscard]] const BuildVolume& volume() const { return m_volume; }
    // New printer dimensions; models keep their placements (not an undo step).
    void setVolume(BuildVolume volume) { m_volume = volume; }

    [[nodiscard]] Boundsd worldBounds(ObjectId id);
    [[nodiscard]] unsigned violations(ObjectId id);
    BoundsCache& boundsCache() { return m_bounds; }

    // Adds a model resting on the plate at a free spot (D3) and selects it. Returns its id.
    ObjectId add(std::shared_ptr<const Mesh> mesh, std::string name, ModelUnit unit, double spacing,
                 std::shared_ptr<const ModelSource> source = {});
    // Adds with an exact placement (no free-spot search), e.g. a located missing model of a project.
    ObjectId addPlaced(std::shared_ptr<const Mesh> mesh, std::string name, const Placement& placement,
                       std::shared_ptr<const ModelSource> source = {},
                       std::shared_ptr<const SupportSet> supports = {},
                       std::shared_ptr<const HollowState> hollow = {});
    // Replaces the whole scene (a project was opened): new ids, empty history and selection.
    void replaceAll(std::vector<SceneObject> objects, SupportPlate plate = {});
    // Points every object using `from` to `to` (embed / link); one history step.
    bool replaceSource(const ModelSource* from, std::shared_ptr<const ModelSource> to);
    // The current state (for "modified since saved" comparisons).
    [[nodiscard]] const SceneState& state() const { return m_history.current(); }
    // Duplicates the given objects (same rotation, scale, unit), each at a free spot; selects the copies.
    std::vector<ObjectId> duplicate(const std::vector<ObjectId>& ids, double spacing);
    void remove(const std::vector<ObjectId>& ids);
    void clear();
    // Records a new placement for one object; mergeKey merges consecutive edits (see History).
    // gesture: part of one interactive gesture (gizmo drag): all pushes with the key form one undo step.
    bool setPlacement(ObjectId id, Placement placement, const std::string& mergeKey = {},
                      bool gesture = false);
    // End / cancel a gesture started with setPlacement(id, ..., key, true).
    void endGesture(ObjectId id, const std::string& key);
    bool cancelGesture(ObjectId id, const std::string& key);
    // Row arrangement of all objects (D4).
    void arrange(double spacing);

    // Supports (one history step each). The first support of a model lifts it to plate().modelElevation().
    [[nodiscard]] const SupportPlate& plate() const { return state().plate; }
    std::optional<SupportId> addSupport(ObjectId id, Support support);
    std::size_t removeSupports(const std::vector<std::pair<ObjectId, SupportId>>& ids);
    void clearSupports(const std::vector<ObjectId>& ids);
    // Replaces supports by (object, support id) keeping their ids; unknown ids are ignored. With `gesture`
    // all calls with the same key form one undo step until endGesture(0, key) / cancelGesture(0, key).
    // Returns true if changed.
    bool setSupports(const std::vector<std::pair<ObjectId, Support>>& supports,
                     const std::string& mergeKey = {}, bool gesture = false);
    // Replaces an object's hollow settings and drain holes (null: solid, no holes). mergeKey/gesture as in
    // setSupports. Returns true if changed.
    bool setHollow(ObjectId id, std::shared_ptr<const HollowState> hollow, const std::string& mergeKey = {},
                   bool gesture = false);
    // Changes the raft/lift settings and re-lifts every supported model.
    void setSupportPlate(SupportPlate plate);

    bool undo();
    bool redo();
    [[nodiscard]] bool canUndo() const { return m_history.canUndo(); }
    [[nodiscard]] bool canRedo() const { return m_history.canRedo(); }

    // Selection (not part of the history).
    [[nodiscard]] const std::vector<ObjectId>& selection() const { return m_selection; }
    [[nodiscard]] bool isSelected(ObjectId id) const;
    void select(ObjectId id); // only this one (0 clears)
    void toggle(ObjectId id);
    void setSelection(std::vector<ObjectId> ids);
    void selectAll();
    void clearSelection() { m_selection.clear(); }

private:
    void commit(SceneState next, const std::string& mergeKey = {}, bool gesture = false);
    void afterHistoryMove();
    std::optional<Vec2d> freeSpotFor(const SceneObject& object, const std::vector<SceneObject>& others,
                                     double spacing);

    BuildVolume m_volume;
    History<SceneState> m_history;
    std::vector<ObjectId> m_selection;
    ObjectId m_nextId = 1;
    BoundsCache m_bounds;
};

} // namespace resintinker::core
