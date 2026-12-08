# Proposal

## Why

Three things every resin slicer has and ResinForge lacks:
- No way to look inside a model by height: to see the inner walls of a hollowed model, the lattice, or where supports
  meet the model, the user has to rotate around it.
- When placing supports, the size of the layer at the point under the cursor is unknown (a thin spike and a wide flat
  ceiling need different supports). Requested earlier as "cross-section at the cursor".
- No indication of where the camera looks from, and no quick way to snap to a side view.

## What Changes

- **Layer range slider** on the left edge of the viewport, in every mode: two handles (bottom and top) on a scale of
  layers with the Slice resin's layer height. Everything above the top handle and below the bottom one is cut away in
  the view; the cut faces are filled with a solid cap color. Labels show the layer number and height. The wheel over
  the slider moves the nearer handle by one layer, double-click resets a handle. View only: slicing, export and the
  project do not change; clicks pass through the cut-away parts.
- **Section under the cursor** in every mode while its switch is on: while the cursor is over a model, the outline of all
  models' section at the height of the point under the cursor is drawn, with a label (area in mm², layer number,
  height). A switch in the View block turns it off (on by default).
- **View cube** at the top left of the viewport: turns with the camera, labeled faces (Top, Bottom, Front, Back, Left,
  Right) and colored axes; a click on a face turns the camera to that side, on an edge or corner to the view between
  them (animated, about 0.3 s, around the current orbit center).

## Non-goals

- Changing the Layers preview of the Slice mode (its slider is replaced by this one in a later change, with rulers and
  per-layer time).
- Collapsible side panels (next change).
- Clipping the plate and the raft; storing handle positions in projects.
- No network use.

## Capabilities

### New Capabilities

### Modified Capabilities
- `viewport`: Layer range slider, Section under the cursor, View cube (added).
- `view-panel`: View block (Section under the cursor switch).

## Impact

- `src/app/shaders/mesh.*`, `flat.*`: two clip heights (world Z) in the uniform buffer; discard outside; back faces of
  clipped meshes drawn in the cap color.
- `src/app/viewportrenderer.*`, `viewportitem.*`: clip range, cursor section lines, view cube geometry or overlay.
- `src/core`: `sliceContours(mesh, linear, translation, z)` → segments (triangle/plane intersection), area of the
  closed loops; tests.
- `src/core/camera.hpp`: animated turn to a direction around the orbit center.
- QML: `LayerRangeSlider.qml`, `ViewCube.qml` (or a renderer overlay), View block switch.
- Settings: `view/cursorSection`.
- Tests: core (contours, area), `--self-test-viewport-tools` (clip by pixels, clicks through the cut part, section label
  vs analytic area, cube click turns the camera), perf (orbit FPS with clipping on).
