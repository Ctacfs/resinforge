# Design

## Context

See proposal.md for motivation and `specs/` for behavior. Today `ViewportItem` owns a single
`core::Mesh` that the load worker centers on the plate (`Mesh::placeOnPlate`); the renderer uploads
its positions once into an immutable vertex buffer and draws with `mvp = proj * view` (no model
matrix). Shading is computed from screen-space derivatives of the view-space position, so no normals
are stored.

## Goals / Non-Goals

**Goals:** the Transform mode as specified, responsive with multi-million-triangle models, with all
placement math in Qt-free, unit-tested core code; a placement model that later extends to several
models, slicing and supports.

**Non-Goals:** see proposal (gizmo, multiple models, lay-on-face, SpaceMouse object control).

## Decisions

### D1. Never touch vertices: base matrix + editable delta

The mesh vertices stay exactly as loaded (centered once at load, in file units). Placement lives in
`core::Placement`:

```
struct Placement {
    double unitScale = 1.0;      // 1, 10, 25.4: file units -> mm
    Mat3d  base = identity;      // accumulated rotation*scale from previous "Apply"s
    Vec3d  rotationDeg{};        // delta Euler angles, extrinsic X then Y then Z (plate axes)
    Vec3d  scale{1, 1, 1};       // delta scale along plate axes
    Vec2d  position{};           // footprint center relative to plate center, mm
    double elevation = 0;        // lowest point above the plate, mm
    bool   keepOnPlate = true;
};
```

World matrix: `M = T(t) * S * R * base * U`, where `U = unitScale`, `R = Rz*Ry*Rx`, and `t` is
computed so that the transformed bounding box has its footprint center at `position` and its minimum
Z at `elevation` (0 when `keepOnPlate`). Rotation and scale therefore act "around the model center"
without a separate pivot, and the position semantics in the spec hold by construction.

- **Apply** = `base = S * R * base`, `rotationDeg = 0`, `scale = 1`. The world matrix and position
  are unchanged, so the model does not move. No vertex work at all — this is why Apply is instant and
  undo of Apply is trivial.
- **Reset** = `rotationDeg = 0`, `scale = 1`.
- **Quick rotation** = `R' = Rq(axis, step) * R`, then decompose `R'` back into extrinsic XYZ Euler
  angles (handle gimbal lock at Y = ±90° by fixing X = 0); fields show the decomposed angles
  normalized to (−180°, 180°].
- Matrices are kept in double precision; the renderer gets a float `QMatrix4x4`.
- **Scale along plate axes (after rotation)** keeps the mm size fields exact (`size = scale *
  size(R * base * U * mesh)`). With the default proportional lock this is identical to local scaling;
  non-uniform scaling of a rotated model stretches along plate axes, which is what the size fields
  show. After Apply, local and plate axes coincide again.

Alternative rejected: baking the transform into vertices on Apply. It costs a full vertex rewrite and
re-upload, needs a copy of the old mesh (72 MB at 2 M triangles) for undo, and accumulates rounding.
Slicing will consume `mesh + M` directly.

### D2. World bounds: parallel reduction over vertices

Several things need the exact transformed AABB: the translation `t`, size fields, the build volume
check and fit-to-view. `core::transformedBounds(positions, Mat3d linear)` transforms all vertices and
reduces min/max, split across `std::thread::hardware_concurrency()` chunks (plain `std::jthread`,
core stays Qt-free; below ~200 k vertices it runs single-threaded). A 2 M triangle model is 6 M
vertices; one core does roughly 1–2 GVert/s for this loop, so the 5 ms budget holds with margin.
It runs on the GUI thread synchronously because the result is needed to place the model in the same
frame; the benchmark guards the budget.

Alternatives considered: a convex hull of the mesh (exact and tiny, but a quickhull implementation is
far more code and load-time cost), and transforming the 8 corners of the base AABB (cheap but
inexact — models would float above or sink into the plate after rotation).

### D3. Controller split

- `core::Placement` + free functions (`worldMatrix`, `eulerFromRotation`, `rotateAboutPlateAxis`,
  `transformedBounds`, `volumeViolations`) — pure, unit-tested.
- `core::History<T>`: generic undo/redo stack of snapshots with merge keys and a time window
  (`push(state, mergeKey, now)`); `Placement` snapshots are ~150 bytes, so snapshots beat commands.
- `app::TransformController` (QObject, QML singleton like `Preferences`): owns the `Placement` and
  history of the current model, exposes field values / enabled states / warnings as properties and
  `Q_INVOKABLE` actions (`setPosition(axis, v)`, `rotateStep(axis, sign)`, `setScalePercent`,
  `setSizeMm`, `apply()`, `reset()`, `setUnit()`, `undo()`, `redo()`...). It emits
  `placementChanged`, on which `ViewportItem` updates the model matrix and calls `update()`.
- The mesh's base-vertex bounds are not enough after rotation, so the controller holds a
  `shared_ptr<const Mesh>` (the same one the renderer has) for `transformedBounds`.

### D4. Rendering and picking

`ViewportItem` passes the float model matrix to the renderer during `synchronize()`; the mesh UBO
gets `mvp = proj * view * model` and `modelView = view * model` (layout unchanged). Derivative-based
flat shading stays correct under non-uniform scale. The UBO also gets the color: normal grey or a red
tint when the build volume check fails. The pick pass uses the same matrices, so zoom-to-cursor works
on the transformed surface. Fit-to-view uses the world AABB.

### D5. UI structure

- `Main.qml`: a `ModeBar` (three `TabButton`-like buttons; Supports/Slice disabled with a tooltip)
  under the menu; a right-hand `StackLayout` panel area (~300 px) selected by mode; the viewport fills
  the rest. Panels are separate files (`TransformPanel.qml`, later `SupportsPanel.qml`, ...).
- `TransformPanel.qml`: three collapsible sections, a footer with Apply / Reset and the volume
  warning. Fields are a reusable `NumberField.qml` (TextField with a validator accepting `.` and `,`,
  commit on Enter/focus loss, Escape reverts, wheel/arrow steps with Shift ×10, emits `committed(v)`
  with a merge key for history).
- Inch hint: reuse the `ErrorBanner` look as an `InfoBanner` with "Scale ×25.4" and "Dismiss".
- *Edit → Undo / Redo* actions with `StandardKey.Undo` / `StandardKey.Redo` (gives Ctrl+Shift+Z and,
  on Windows, Ctrl+Y). Shortcuts are ignored while a text field has focus so text-field undo still
  works.

### D6. Units and preferences

`SettingsStore` gains `import/defaultUnit` (`mm|cm|inch`, invalid → mm) and `Preferences` an
`importDefaultUnit` property plus an "Import" page. On load the controller resets the placement with
`unitScale` from the setting, then checks the inch hint condition (all world sizes < 10 mm and unit ≠
inch). The hint is dismissed by any transform action, by loading another model, or explicitly.

## Threading

- STL loading stays in the existing worker; centering at load stays there.
- All transform actions run on the GUI thread: they change a few doubles and run
  `transformedBounds` (≤ 5 ms at 2 M triangles, D2). Nothing else is heavier than ~1 µs.
- No vertex buffer is re-created or re-uploaded on transform; only the 144-byte UBO changes.

## Performance targets and measurement

| Target | Measured by |
|---|---|
| `transformedBounds` ≤ 5 ms for 2 M triangles on the reference machine | `tests/core/bounds_perf_test.cpp` (gtest, prints timing; the hard assertion uses a generous 50 ms so CI runners pass) |
| Transform edit visible in the next frame, no buffer upload | `--self-test-transform`: applies scripted transforms and checks the renderer's upload counter stays unchanged and frames are produced |
| Rotation of a 2 M triangle model keeps ≥ 60 FPS orbit | existing `--bench-orbit` run after a transform |

## Risks / Trade-offs

- **Euler angle display after quick rotations can look surprising** (e.g. 180/0/180). Mitigated by
  Apply (the user's mental model) and by normalizing; documented in the spec scenario.
- **Plate-axis non-uniform scaling of rotated models shears relative to the model** — accepted (D1);
  proportional lock is on by default.
- **Synchronous bounds on the GUI thread** — fine up to ~2–5 M triangles; if larger models appear,
  switch the hint/size update to a worker and place using the previous frame's bounds.

## Open Questions

None.
