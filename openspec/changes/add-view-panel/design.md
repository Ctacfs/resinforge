# Design

## Context

See proposal.md and the delta specs. Today every render item is opaque, support geometry of a model is one mesh per
style (valid / selected / invalid), and Fit / Reset / SpaceMouse status sit in the top bar of `Main.qml`.

## Decisions

### D1. Categories on render items
`RenderItem` gains `category` (Model, Plate, Raft, Stems, Tips, Overlay). Overlay (ghost tip, orbit marker, gizmo)
ignores the view settings. The viewport keeps a `ViewState {mode per category, opacity}`; the renderer reads it per
frame, so a change costs one frame and no upload (vertex buffers are keyed by mesh pointer as today).

### D2. Support geometry in three parts
`SupportGeometry` holds raft / stems / tips meshes for each style (valid, selected, invalid). Tips = contact disc,
cone and joint sphere; stems = stem, base, model-to-model end and bridge span. The slicer receives the concatenation
of the valid parts (same triangles as today), so slicing results stay identical; a unit test compares them. Display
caches stay keyed as today.

### D3. Transparency
A second mesh pipeline with alpha blending (src alpha, one minus src alpha), depth test on, depth write off, back
faces culled. Frame order: opaque items, then semi-transparent items sorted back to front by the distance from the
camera to their world bounds center (per item, not per triangle: cheap and good enough for a few hundred items).
Opacity is a uniform. Plate grid and volume outline use the existing line/fill pipelines with a blended variant.

### D4. Picking
The GPU pick pass (zoom, select, pivot, gizmo body) skips hidden categories. CPU picking of supports skips hidden
stems/tips: `castRay` gets a model filter, `pickSupport` is skipped when both stems and tips are hidden; with only
tips hidden the capsule test still uses the whole support (simple and predictable).

### D5. Settings
`ViewSettings {modes[5], opacity, viewCollapsed, platesCollapsed}` in `SettingsStore` (group `View`), validated like
the other groups. QML singleton `View` exposes them; the viewport subscribes.

### D6. Panel layout
`ScenePanel.qml` becomes a column of `PanelBlock` (header with ▸/▾, collapsible): `ViewBlock.qml` and the Plates block
(plate row + existing model list + Clear plate). The three-state switch is a small segmented control (● ◐ ○ with
tooltips). The top bar loses Fit, Reset view and the SpaceMouse indicator; the View menu keeps Fit/Reset.

## Risks / Trade-offs

- Per-item sorting can show wrong overlap order between intersecting transparent items (e.g. a model and its stems):
  acceptable for a display aid; per-pixel order-independent transparency is out of scope.
- Semi-transparent models show their own back faces culled, so inner walls of hollow models are not visible yet.
