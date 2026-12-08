# Design

## Context

The renderer draws models, supports, holes and overlays with `mesh.*` (lit) and `flat.*` (unlit) shaders through a
`QQuickRhiItem`. Picking is CPU-side (BVH ray casts, `ViewportItem::rayAt`). The resin profile's layer height lives in
`ResinController::effective()`. The left panel (`ScenePanel.qml`) overlays the viewport's left edge.

## Goals / Non-Goals

**Goals:** a two-handle height clip at full frame rate; a layer section outline at the hovered height that updates
within a frame on a 2M-triangle model; a view cube that matches the camera exactly and snaps the view.

**Non-goals:** slider in the Layers preview (later change), clipping the plate/raft, capping by exact polygon
triangulation.

## Decisions

### D1. Clip in the shaders
Uniforms `clipLow`, `clipHigh` (world Z, mm). Fragment shaders `discard` outside. Default: −∞…+∞ (no cost besides one
compare). Applies to models, supports (stems, tips, joints, bases), drain hole cylinders, ghosts and previews; not to
the plate, grid, build volume outline, raft, orbit marker, gizmo, island and trapped markers (markers above the top
handle are hidden, since their point is cut away).

### D2. Cap color with back faces
Models are closed: when the clip opens a model, the camera sees its inside, i.e. back faces. The model pipeline draws
back faces too (cull none when the clip is active) and the fragment shader paints back-facing fragments in the flat
cap color (gl_FrontFacing). No stencil pass, no extra geometry; same draw calls. Open meshes show their inside in the
cap color, which is acceptable. Semi-transparent items are drawn in two passes (back faces, then front faces):
their triangles blend unsorted, and mixing cap and surface colors in triangle order would show as blotches. When the clip is the full range the cull mode stays back faces.

### D3. Slider scale
Positions are layer indices `0..N` where `N = ceil(top of the highest object / layerHeight)` (objects incl. supports);
the clip height of index `i` is `i × layerHeight`. A layer height change keeps the handles at the same height (rounded to
the nearest layer). Handles are clamped `low < high`; the top handle at `N` and the bottom at `0` mean no clip. The
slider is a QML item on the left edge of the viewport, right of the left panel, vertically between the view cube and
the bottom; it is hidden while the plate is empty.

### D4. Picking through the cut part
`rayAt` users go through one helper: a ray hit whose world Z is outside the clip range is skipped and the cast
continues (BVH `intersect` with `tMin` past the hit), the same way hidden categories are skipped. So clicks, hover
previews, double-click orbit centers and zoom to cursor ignore the cut-away part.

### D5. Section under the cursor
Core: `sliceContours(mesh, linear, translation, z)` → line segments (triangle/plane intersection), and
`contourArea(segments)` (segments chained into loops, signed shoelace sum with the nonzero rule as the slicer; outer
minus holes). Computed in a worker when the hovered layer changes (layer = floor(z / layerHeight), z at the layer
middle as the slicer samples), cached per (scene version, layer); the result is drawn as thick lines (flat shader,
overlay, not depth tested so it shows through the model edge) and a label near the cursor. Cost: one pass over the
triangles (~4 ms for 2M triangles on the reference machine), never on the UI thread. Shown in every mode while the View
block switch is on and the cursor is over a model; hidden during drags (gizmo, holes, supports, handles) and
navigation, so it never trails the cursor while the view moves.

### D6. View cube
A QML Canvas at the top left of the viewport (right of the left panel), painted orthographically from the camera's
right/up/back vectors (`ViewportItem::viewBasis`, updated when the camera moves), so it rotates exactly with the view;
labels are drawn in each face's plane with an affine transform. Simpler than a renderer pass and costs nothing while
the camera is still. Picking: the click is mapped onto the front-facing face it hits, and a 3×3 grid on that face gives
the face, its 4 edges or its 4 corners (together the 6 faces, 12 edges and 8 corners). A click
animates the camera rotation (slerp, 0.3 s) to look along the region's direction, keeping the orbit center and distance;
Top looks straight down with +Y up on screen. Axis colors: X red, Y green, Z blue (as the gizmo).

## Risks / Trade-offs

- Back-face caps tint any open mesh's inside; fine for a view aid.
- The section label is per hovered layer, not per model; with several models at that height the area is the sum
  (the slicer's layer area at that height).
