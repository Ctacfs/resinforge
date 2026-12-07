# Design

## Context

See proposal.md and the delta specs. Slicing today rasterizes all models and supports together into one RLE image
per layer (`slicer.hpp`); supports live on `SceneObject` as an immutable shared `SupportSet` with snapshot undo;
`SupportController` does CPU picking against cached BVHs; `IslandController` runs a debounced background slice.
Hollowing reuses these patterns.

## Decisions

### D1. Data model
`HollowState { bool enabled; double wall; std::vector<DrainHole> holes; HoleId nextId; }`,
`DrainHole { HoleId id; SupportTip at; std::optional<Vec3d> axis; double diameter, depth; std::vector<SupportTip>
channels; }` (`axis`: a tilted direction set with the handle, null = the surface normal; points and
normals in mesh coordinates, so holes follow every transform). `SceneObject` gains
`std::shared_ptr<const HollowState> hollow` (null: solid, no holes), replaced and never mutated, like `supports`;
`Scene::setHollow(object, state, gestureKey)` gives one undo step per edit or drag (same gesture mechanism as
`setSupports`). Duplicating a model copies its hollow state.

Hole geometry (world, `n` = the axis, or the surface normal without one): axis from `p0 = contact + n·0.5 mm` (outside the surface) to `p1 = contact − n·depth`,
radius `diameter/2`. A channel with end tip `e`: from `e.point + e.normal·0.5` to the point of the hole axis at
`e.point.z`, clamped to `[p1, contact]` along the axis.

### D2. Slicing pipeline
`SliceObject` gains an optional hollow description (wall, world-space hole and channel cylinders). The slicer
rasterizes non-hollowed objects together as today. Each hollowed object is rasterized into its own RLE layers, hollowed
(D3), cut (D4) and merged into the shared layers by a per-pixel maximum (union of coverage). Objects are processed one
after another so only one object's private layers and cavity buffers exist at a time. Supports and rafts are
separate slice objects and are never hollowed.

### D3. Cavity in 3D
The cavity is the inside of the model eroded by a ball of radius `wall`, computed on a **cavity grid** over the
object's bounding box: cell = the pixel size rounded up to a whole number of pixels near 0.1 mm (3×3 pixels on the
Mono 4K), one grid layer per print layer. A cell is inside when its pixels are at least half lit.
1. Per layer, an exact 2D squared Euclidean distance transform to the nearest outside cell
   (Felzenszwalb–Huttenlocher, separable, linear).
2. Along Z, the same 1D lower-envelope transform per column with the layer height as spacing, giving exact 3D
   distances. Squared distances are capped at `(wall + cell)²` and stored as `uint16` in cell units.
3. A cell is cavity when its distance exceeds `wall`.
The Z pass needs whole columns, so it runs in chunks of layers with an overlap of `wall / layerHeight` on each side;
the chunk size is chosen so buffers stay under 150 MB (about 100 MB for the 50 mm benchmark model). Both passes run on
the thread pool. Cavity cells clear their pixels in the object's layers (the staircase edge is inside the model and
never printed). Thin parts (thinner than twice the wall) stay solid by construction.

### D4. Holes and channels in layers
For each layer and each cylinder crossing the layer plane, the pixels of its bounding rectangle whose centers lie
within the radius of the axis segment are cleared in the hollowed object's layers (hard edges). A few holes cost a
few thousand pixels per layer. Holes on a model with Hollow off are not cut.

### D5. Trapped resin
On the cavity grid, after hollowing and cutting the holes (rasterized on the grid too), empty cells are connected
across the layer stack: runs of empty cells per row are linked with overlapping runs in the neighboring rows of the
same layer and in the same row of the previous layer (union-find; linear in runs). Components touching the grid
border or the layer above the top are outside; below the first layer the plate is closed for a model whose lowest
point is on the plate and open for a lifted model. Remaining components of at least 1 mm³ are closed cavities with
their volume and center.
- **Background (Hollow mode)**: for each hollowed model, a coarse slice of that model alone (0.1 mm pixels and layers,
  no anti-aliasing), then D3 + D5. Debounced 1 s, cancelled on changes, like `IslandController` (shared helper).
- **Real slice**: D5 runs on the grid built in D3, so the Slice panel gets the count for free.

### D6. Hollow mode interaction
`HollowController` (QML `Hollow`) mirrors `SupportController`: CPU picking with `ViewportItem::rayAt` against the BVH
cache. A click on a hole capsule selects it; otherwise a click on a surface places a hole there and selects it and its
model. Pressing on a selected hole and dragging slides it along the surface (one undo step, Esc / right button
cancel). E + clicks add channels to the active hole; X/Delete remove selected holes or the selected channel. The panel
binds to the selected model's settings and the new-hole diameter and depth (depth follows wall + 1 mm until edited).

### D6b. Tilting a hole
A selected hole shows a tail along its axis from the outer end with a screen-space handle (drawn and hit like the
Free edit handles). Dragging the handle moves it on the plane through its start position facing the view; the hole's
axis points from the contact point to it, limited to 80° from the surface normal, one undo step per drag. Dragging the
hole keeps the tilt where the new surface allows it. "Reset direction" clears the axis.

### D7. Display
Holes are extra `RenderItem`s in a new "Drain holes" view category (default semi-transparent), with styles normal,
selected and active (same colors as supports). Closed cavity markers reuse the island marker drawing.

### D8. Mode bar
Modes become Transform / Hollow / Supports / Slice with Ctrl+1…4; existing self-tests that send Ctrl+2 / Ctrl+3 are
updated.

### D9. Project format
Per object: `"hollow": {"enabled": b, "wall": mm, "holes": [{"p": [x,y,z], "n": [x,y,z], "diameter": mm,
"depth": mm, "axis": [x,y,z] (optional), "channels": [{"p": [...], "n": [...]}]}]}`. Missing key: solid, no holes. Values are validated against
the same limits as the panel.

## Risks / Trade-offs

- The cavity follows a 0.1 mm grid, so the wall is accurate to about one cell; walls are typically 1.5–3 mm.
- The cavity is not visible in the 3D view (layer preview only); a 3D cross-section is a later change.
- Without infill, cavity ceilings appear as islands; that is accurate and is what `add-infill` addresses.
- Resin trapped in pockets smaller than 1 mm³ is not reported.
