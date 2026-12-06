# Design

## Context

See proposal.md and the delta specs. Supports are immutable `SupportSet`s on `SceneObject`s with tips in mesh
coordinates; history supports gestures (one undo step per drag). The slicer is fast (~0.5 s for 1,000 layers) and
`SliceController::makeInput` already builds models + support meshes.

## Decisions

### D1. One scene op for edits
`Scene::setSupports(vector<pair<ObjectId, Support>>, mergeKey, gesture)` replaces supports by id (same ids). Drag and
G use it as a gesture (`endGesture`/`cancelGesture` like the transform gizmo), Apply to selected as a single step.

### D2. Tip drag
On press in the Edit tool, the CPU support pick returns the support and the ray distance; the hit point is compared
with the tip ends (contact A / B in world space): within 1.5 × tip length of an end of a *selected* support starts a
drag of that end, otherwise the press orbits as usual. Each move casts the cursor ray against the owner object only
(its BVH) and sets that end's point and normal (mesh coordinates). Validity (faces up, blocked bridge) is shown live
by the usual red highlight.

### D3. G move
At G: remember the surface point under the cursor (any visible model; if none, the point on the plane through the
selection centroid facing the camera) and the selected supports. Each move: offset = current point − start point
(same surface/plane rule); each tip end: world = start world + offset, then ray from the camera through that point
against the owner object; the nearest hit within 10 mm of the target becomes the new tip, else the support keeps
its start position and the panel message counts it. Click/Enter → `endGesture`; Esc/right → `cancelGesture`. Keys while moving go to
the move (Esc/Enter), the rest is ignored.

### D4. Apply to selected
`SupportController::applyToSelected()` copies `m_effective.params` into each selected support in one `setSupports`.

### D5. Overhang tint
The mesh fragment shader already computes a face normal facing the viewer; for visible faces of closed models this
is the outward normal. A per-frame `vec4 overhang` in the mesh uniforms carries the world up direction in view space
and cos(threshold); a face's slope from the horizontal equals the angle between its normal and straight down, so
faces with dot(n, −up) > cos(threshold) get mixed toward red. Only model items in the
Supports mode (flag in `info.y`). No vertex upload, no CPU work.

### D6. Islands
`core::findIslands(const SliceResult&, threshold=128)` → vector of {layer, z, areaMm2, center (world)}. Per layer:
runs with value ≥ threshold are labelled into components with union-find (runs of adjacent rows that overlap in x
join); a component is an island if none of its runs overlaps a lit run of the previous layer (two-pointer merge of
sorted runs per row). Linear in the number of runs; layers are processed in parallel (each needs only itself and the
previous layer). Pixel → world uses the printer mirroring/orientation inverse that the slicer applies.

`IslandController` (QML `Islands`): watches scene/support/plate/printer/resin changes (fingerprint like
`SliceController`), debounces 1 s, runs slice + detection in a `std::jthread` with a stop token, publishes results on
the UI thread. It owns its own slice result (not the Slice panel's) and drops it after detection (only islands kept).

### D7. Markers
Islands are drawn as small red octahedra (constant screen size like the orbit marker) in the Supports mode, with the
depth test after the opaque models (a model in front hides them; the list keeps them findable; user feedback); at most 500 markers, the list shows the count beyond.

### D8. Settings
`ViewSettings` gains `overhangs` (true), `overhangAngle` (45, 10–80), `islands` (true) and `islandMinPixels`
(2, 1–100); View block rows.

## Risks / Trade-offs

- A face seen from inside a semi-transparent model gets the viewer-facing normal and may be tinted wrong; acceptable
  for a hint.
- Island check reslices everything on each change (~0.5–2 s in the background); incremental slicing is out of scope.
- Islands at the pixel level can flag tiny AA specks; regions under the minimum size (View block, default 2 px) are
  ignored.
