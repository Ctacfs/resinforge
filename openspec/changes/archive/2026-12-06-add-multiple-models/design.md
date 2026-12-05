# Design

## Context

See proposal.md and `specs/`. Today `ViewportItem` owns one `shared_ptr<const Mesh>`, loads files
itself, and `TransformController` holds the single `Placement` plus a `History<Placement>`. The
renderer draws one vertex buffer with one uniform buffer; the pick pass renders the eye distance into
a 1×1 `R32F` target for zoom-to-cursor.

## Goals / Non-Goals

**Goals:** a Qt-free scene model with ids, selection and snapshot history; per-model placement
reusing `core::Placement`; N models rendered with shared vertex buffers; click selection through the
existing GPU pick pass; a three-column window (common left panel, viewport, mode panel).

**Non-Goals:** group transforms, overlap detection, dense packing, project files (see proposal).

## Decisions

### D1. Core scene with snapshot history

```cpp
using ObjectId = std::uint64_t;
struct SceneObject {
    ObjectId id;
    std::shared_ptr<const Mesh> mesh;   // shared by duplicates
    std::string name;
    Placement placement;
};
struct SceneState { std::vector<SceneObject> objects; };   // equality: ids, mesh pointers, names, placements
class Scene {
    History<SceneState> m_history;      // existing core::History, merge keys like "rot0#17"
    std::vector<ObjectId> m_selection;  // not part of history
    ObjectId m_nextId = 1;
    ...
};
```

Operations: `add(mesh, name, unit)`, `remove(ids)`, `clear()`, `duplicate(ids)`, `setPlacement(id,
placement, mergeKey)`, `arrange(spacing)`, `undo()`, `redo()`, selection helpers (`select`,
`toggle`, `selectRange`, `selectAll`, `clearSelection`). After undo/redo the selection drops ids that
no longer exist.

Snapshots copy the object vector (≈ 250 bytes per object, meshes are shared pointers), so even 500
steps of a 20-model scene are a few MB. Deleted meshes stay alive while an undo step references
them — this is what makes "undo Clear plate" instant; they are freed when the step falls off the
500-step history or is discarded by a new action after undo.

Alternative rejected: command objects per action. Snapshots are simpler, cannot drift, and the
placement history already works this way.

### D2. Bounds cache

World bounds per object are needed for rendering decisions (volume check, fit), free-spot search and
Arrange. `BoundsCache` (core) maps object id → (mesh pointer, linear part, linear bounds); a pure
move hits the cache, a rotation/scale recomputes with `transformedBounds` (≈ 1 ms per million
triangles). Duplicates start with a copy of the original's cache entry.

### D3. Free spot for added models

Footprint = XY extent of the model's linear bounds plus spacing on every side. Candidate centers are
a 1 mm grid over the plate, visited in order of distance from the plate center; the first candidate
whose footprint stays on the plate and overlaps no existing footprint wins (≈ 11 000 candidates ×
N rectangles: well under 1 ms for dozens of models). No candidate → plate center.

### D4. Arrange: row (shelf) packing

Sort models by footprint depth (Y) descending, fill rows left to right within plate width − 2 ×
spacing, start a new row when the next footprint does not fit, then center the whole block on the
plate. Rows that do not fit in the plate depth continue beyond the far edge, so the overflowing
models are flagged by the volume check. Orientation and scale are untouched; X/Y positions change;
keep-on-plate models stay on the plate. One history step.

### D5. App-side controllers

- `SceneController` (QML singleton `Scene`): owns `core::Scene` and the bounds cache, the file loading
  (moved out of `ViewportItem`: one `QtConcurrent::run` per file, `loadingCount` property, errors via
  a signal), actions (`addFiles`, `removeAt`, `removeSelected`, `clear`, `duplicateSelected`,
  `arrange`, `selectAt(row, modifiers)`, `selectObject(id, modifiers)`, `selectAll`,
  `clearSelection`, `undo`, `redo`) and a `ModelListModel` (`QAbstractListModel`: name, triangles,
  outOfVolume, selected). Emits `objectsChanged` (structure), `placementsChanged`,
  `selectionChanged`.
- `TransformController` keeps its QML API but becomes a view of the single selected object: getters
  read that object's placement, actions build a new placement and call `Scene::setPlacement` with a
  per-object merge key. New properties `selectionCount` and `hint` for the panel states.
- Inch hint: `SceneController` remembers the id of the last added tiny model; the hint names it and
  hides when that object changes, is deleted, or another model is added.

### D6. Rendering N models

- `ViewportItem::synchronize` copies a render list: for each object id, mesh pointer, model matrix,
  color (normal / selected / out of volume / both). Copy cost is trivial.
- The renderer keeps vertex buffers in a map keyed by mesh pointer (duplicates share one buffer) and
  drops buffers whose mesh is no longer in the list. The "uploads" counter used by tests counts new
  mesh pointers only.
- One uniform buffer with a 256-byte aligned slot per object
  (`uniformBufferWithDynamicOffset`), grown by doubling; one draw call per object.

### D7. Click selection through the pick pass

- The pick target becomes `RGBA32F`: R = eye distance (as today), G = object index + 1 (exact as a
  float far beyond any realistic object count), 0 = no object. Each object draw sets its index in the
  uniform slot. If `RGBA32F` render targets are unsupported, fall back to the current `R32F`
  distance-only pass and log that click selection is unavailable (list selection still works).
- A pick request carries its purpose (zoom or select). `ViewportItem` treats a press/release of the
  left button with < 4 px movement as a click and requests a select pick at that position; the
  result calls `SceneController::selectObject(id or 0, modifiers)`. Drags keep navigating as before,
  so this works with either orbit-button setting.

### D8. Colors

Normal `#b3bac7` (current), selected `#8fb8f2`, out of volume `#db5c57` (current), selected and out
of volume `#f09a8f`. Outlines are a possible later refinement.

### D9. Window layout

`Main.qml`: `RowLayout { ScenePanel (≈ 240 px) | divider | viewport area | divider | mode StackLayout
(340 px) }`. `ScenePanel.qml` contains the list (`ListView` over `Scene.models`), row delete button and
"Clear plate". "Arrange" and its spacing field sit at the bottom of the Transform panel's Move
section and stay enabled without a single selection (only the per-model controls are disabled and a
hint is shown); the spacing field saves `models/arrangeSpacing` directly
(`Preferences.saveModelSpacing`), without touching other unsaved preference edits. Edit menu gains Delete, Duplicate, Select All; Esc clears the selection
when the viewport or list has focus (text fields keep Esc for reverting).

### D10. Settings

`SettingsStore` adds `models/arrangeSpacing` (0–50 mm, default 5, invalid → default) to
`ImportSettings` (renamed `ModelSettings`); the stored unit key `import/defaultUnit` stays for
compatibility. The Preferences page is renamed "Models".

## Threading

- File loading: one worker per file (thread pool), results added on the GUI thread in completion
  order; superseded-load logic is no longer needed since loads add rather than replace.
- GUI thread: scene operations, bounds (cached; ≤ 1 ms per million triangles on change), free-spot
  search and Arrange (< 1 ms for dozens of models). Duplicate copies a shared pointer and a cache
  entry.
- Render thread: vertex uploads only for new mesh pointers; per frame one dynamic UBO update.

## Performance targets and measurement

| Target | Measured by |
|---|---|
| 20 × 1 M triangles, orbit ≥ 60 FPS | new dev option `--copies <n>` (duplicate the loaded model n−1 times and arrange) + `--bench-orbit` |
| Duplicate within one frame, no mesh copy | self-test: duplicate time < 16 ms and upload counter unchanged |
| Free spot / Arrange negligible | core tests print timings for 50 models |

## Risks / Trade-offs

- **Memory held by undo history** after deleting large models (D1) — bounded by the history limit;
  acceptable for a desktop tool, documented.
- **RGBA32F availability** on very old GPUs — fallback keeps the app usable.
- **Moving loading into `SceneController`** touches the dev options (`--grab`, `--bench-orbit`,
  self-tests), which poll the viewport's `loading`; they will use the scene's `loadingCount`.

## Open Questions

None.
