# Proposal

## Why

Large resin prints are usually hollowed to save resin and reduce suction forces. A cavity is useless without drain
holes (trapped resin cracks the print later), and models printed directly on the plate (technical parts) need a
channel sideways because the plate blocks a hole on the bottom face. The user agreed on a hybrid: holes are objects
on the model (like supports), while the cavity and the holes are cut in the layers at slice time, which works on
broken art meshes and needs no mesh booleans. Exporting a hollowed STL is not needed.

## What Changes

- New **Hollow** mode between Transform and Supports (modes become Transform / Hollow / Supports / Slice,
  Ctrl+1…4). Its right panel holds the shell settings, drain holes and, later, the infill.
- Per model: **Hollow** switch and **wall thickness** (default 2 mm, 0.5–10 mm). Stored in the scene (undo) and in
  projects; the model list marks hollowed models.
- **Drain holes**: one per click on the model surface; diameter (default 3 mm, 1–10 mm) and depth (default wall
  thickness + 1 mm), inward along the surface normal; select by click (Ctrl+click adds), drag along the surface,
  X/Delete removes, "Apply to selected" for new values. Stored in model coordinates (follow transforms), saved in
  projects, drawn as semi-transparent cylinders in all modes (new View row "Drain holes").
- **Channels** for models printed on the plate: with an active hole, **E** + click on the surface adds a straight
  channel from the hole axis (at the clicked height, within the hole) to the clicked point; same diameter.
- **Slicing**: hollowed models are sliced on their own, their cavity is computed in 3D from the layer stack (floor
  and ceiling, not just a 2D inset), holes and channels are cut, then they are merged with the other models and
  supports. Supports are never hollowed. Resin volume and time follow.
- **Trapped resin check**: a closed cavity (no path to the outside through holes or channels; the plate counts as
  closed for models standing on it) is reported. Runs in the background in the Hollow mode on a coarse slice
  (switch "Trapped resin" in the View block, on by default) and on every real slice; the Slice panel shows the count.
- The island check (Supports mode) slices hollowed models with their cavities, so cavity ceilings show up as islands
  until infill exists.
- Not included (next change `add-infill`): configurable infill lattice. Also not included: hollowed STL export,
  supports inside the cavity, 3D cross-section view.

## Capabilities

### New Capabilities
- `hollowing`: hollow settings per model, drain holes and channels, cavity and hole cutting in slices, trapped
  resin check, performance.

### Modified Capabilities
- `workspace-modes`: Hollow mode, Ctrl+1…4.
- `view-panel`: Drain holes row, Trapped resin switch.
- `project-files`: hollow settings, holes and channels in projects.
- `support-islands`: the island check slices hollowed models with their cavities and holes.

## Impact

- Core: `hollow.hpp` (settings, holes, channels, cavity computation on a layer stack, hole rasterization, trapped
  resin detection), slicer grouping (per-object images for hollowed models, then merge), `SceneObject` gains a
  shared hollow state.
- App: `HollowController` (QML `Hollow`), `qml/HollowPanel.qml`, mode bar, View block, renderer (hole cylinders),
  `SliceController` / `IslandController` inputs.
- Project format: new optional keys (older projects open unchanged).
