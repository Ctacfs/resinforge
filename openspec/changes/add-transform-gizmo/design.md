# Design

## Context

Placement (`core::Placement`): base matrix + rotation (extrinsic XYZ Euler about plate axes) + scale along
plate axes + position (footprint center) + elevation. `TransformController` edits the single selected model
through `SceneController::setPlacement(id, p, mergeKey)`; the scene history merges equal keys within 1 s.
The viewport already has mouse handling (orbit/pan, click selection via GPU pick, double-click pivot) and a
renderer with flat-color pipelines for the plate (position + color vertices, fill and line pipelines).

## Decisions

### D1. Qt-free gizmo core (`core/gizmo.hpp`)
- `enum class GizmoMode { None, Move, Rotate, Scale }`, `enum class GizmoHandle { None, AxisX, AxisY, AxisZ,
  PlaneXY, PlaneXZ, PlaneYZ, RingX, RingY, RingZ, RingView, Uniform, Body }`.
- `GizmoView { camera, viewport size }` and `gizmoScale(view, center)` = world units for a fixed pixel size
  (from `worldPerPixel` at the center's depth), so the gizmo has a constant screen size.
- `buildGizmo(mode, view, center, highlight, dimmed) -> lines + triangles` (position + color), consumed by
  the renderer.
- `hitTest(mode, view, center, cursor) -> GizmoHandle`: done in screen space — distance from the cursor to
  projected arrow segments, plane squares, ring polylines (48 segments), cubes; tolerance 6 px; nearest wins,
  plane squares and cubes before axes. Microseconds, independent of the model.
- Drag math (pure functions, unit-tested):
  - axis move: closest point between the cursor ray and the axis line through the grab point; delta =
    projection difference along the axis;
  - plane / body move: intersection of the cursor ray with the plane through the grab point;
  - ring rotate: angle between the start and current vectors from the gizmo center, in the ring plane
    (cursor ray ∩ ring plane); when the plane is nearly edge-on (< 10°), fall back to the screen-space angle
    around the projected center; the view ring always uses the screen-space angle;
  - axis scale: ratio of the current to the start distance along the projected axis on screen (≥ 0.01);
  - uniform scale: ratio of screen distances from the projected center.
  - snapping: rounding of the delta (1 mm, rotation step, 5 %).

### D2. Applying a drag to the placement
The drag keeps the placement at drag start and recomputes the new placement from it every mouse move
(no accumulation of rounding):
- move: `position += delta.xy`, `elevation += delta.z` (Z only with keep on plate off);
- rotate: the gizmo anchor — the mesh's own bounding-box center mapped by the world transform — is kept at
  its drag-start X/Y by shifting the position after solving the new placement (the footprint center alone
  would follow the bounding box, which changes with the angle, and made asymmetric models and the gizmo
  wander). The gizmo is always drawn at this anchor, so it moves with the model but not when it turns;
  `R_new = Rot(axis, angle) · R_start` with `Placement::rotateAboutWorldAxis(axis, degrees)` →
  `eulerFromRotation` (generalizes the existing `rotateAboutPlateAxis`); the footprint center and drop to
  plate follow from `solvePlacement` as for the step buttons;
- scale: `scale = scale_start * ratio` (per axis or all), clamped like the fields.

### D3. One drag = one undo step, cancel
`History::push` gets a "gesture" flag: pushes with the same key and the flag set merge regardless of the
time window. `History::cancelGesture()` restores the state before the gesture's first push and removes that
step (no redo entry). The scene exposes `setPlacement(id, p, key, gesture)` and `cancelGesture()`. The key is
`gizmo#<drag counter>`, so two drags never merge.

### D4. Interaction in `ViewportItem`
- Hover: `setAcceptHoverEvents(true)`; `hoverMoveEvent` runs `hitTest` and updates the highlighted handle
  (repaint only when it changes).
- Press (left) on a handle → drag starts (no navigation, no selection pick); press on the selected model's
  body with the move gizmo active → body drag. The body test needs the pick pass, so a press with the move
  gizmo active and no handle hit issues a `Select` pick first; if it reports the selected model, the drag
  starts at the picked surface point (events in between are buffered as the latest cursor position).
  Otherwise navigation proceeds as before.
- Move → drag update; release → end gesture; Esc or right button → cancel.
- SpaceMouse motion during a drag re-runs the drag update with the last cursor position, so the model
  follows the cursor in the moving view.
- Shortcuts G/R/S/Esc are QML `Shortcut`s in the Transform mode; text fields take precedence because they
  accept the key events first.

### D5. Rendering
The renderer gets a small dynamic vertex buffer for the gizmo (rebuilt in `synchronize` when the gizmo
state changes: mode, handle, center, camera) and draws it after the models with depth test off using the
existing flat fill/line pipelines (new pipeline variants with depth test disabled). A few hundred vertices,
no per-frame cost when hidden.

### D6. Label
`ViewportItem` exposes `gizmoLabel` (text) and `gizmoLabelPos`; a QML `Label` with a dark background is placed
next to the cursor during a drag.

### D7. Mode state
`TransformController` owns `gizmoMode` (QML property). The viewport reads it plus `hasModel` and the current
`WorldTransform` (center) from the controller; the mode is shown only in the Transform workspace mode
(`Main.qml` sets `viewport.gizmoEnabled: window.mode === 0`).

## Implementation notes

- Rotate/scale drags recompute the exact world bounds (parallel vertex pass, ~2 ms per 1 M triangles) so the
  model stays on the plate while dragging; measured 4.4 ms per update on 2 M triangles. Move drags reuse the
  cached bounds. The responsiveness requirement was adjusted accordingly (hit test < 1 ms, move < 1 ms,
  rotate/scale ≤ 5 ms at 2 M).
- Esc during a drag is taken by a window-level event filter installed for the drag's duration; otherwise
  the focused item (e.g. the model list) would get it and clear the selection.
- The pick pass consumes the first resource update batch; the gizmo vertex upload takes a new batch then.

## Risks

- Ring dragging near edge-on views is unstable → screen-space fallback (D1).
- Body drag needs an asynchronous pick before the drag starts; there is at most one frame of latency.
- Euler angles after free rotations look arbitrary (as with the step buttons); Apply resets them.
