# Design

## Context

See proposal.md and the delta specs. `hollowLayers` (src/core/hollow.cpp) works on one hollowed model's own RLE
layers: it builds an inside mask on a cavity grid (cells of ~0.1 mm, whole pixels and layers), computes 3D distances in
z chunks, clears cavity cells and hole pixels layer by layer (in parallel), then links empty cells across chunks with
a union-find for the trapped resin check. Chunks go bottom to top. Holes are world-space `HoleCylinder`s.

## Decisions

### D1. Data model
`InfillSettings { bool enabled = false; double cellMm = 8.0; double strutMm = 1.2; bool braces = true; }` with
limits (cell 3–30, strut 0.5–5, strut < cell / 2) and validation, stored in `HollowState::infill` (so `setHollow`
gives undo, duplicate copies it, the outdated fingerprint and the project carry it). `HollowState::operator==`
stays defaulted.

### D2. Lattice geometry
World coordinates, anchor `A` = the center of the model's world bounds in X and Y, and its bounds' minimum in Z (so the
lattice moves with the model and nodes do not depend on the plate height). With `s` the cell size, `r` the strut
radius, `u = x − A.x`, `v = y − A.y`, `w = z − A.z`, and `m(t) = t − s·round(t / s)` (signed offset to the nearest
grid line):
- pillar: `m(u)² + m(v)² ≤ r²`;
- braces in the planes `v ≡ 0` (`|m(v)| ≤ r`): the two diagonal families `u − w ≡ 0` and `u + w ≡ 0`, a point is
  inside when `|m(u − w)| / √2 ≤ r` or `|m(u + w)| / √2 ≤ r`; the same with `u` and `v` swapped for the planes
  `u ≡ 0`.
Each diagonal goes from a node to the node one cell over and one cell up, so braces meet pillars at nodes every
`s` in Z. The test is a handful of multiply-adds per pixel and only runs on cavity pixels.

Approximate fill share (shown in the panel): `π r² (1 + 4√2·[braces]) / s²`, clamped to 100 %; it ignores the
overlaps at nodes and crossings, which is fine for an estimate.

### D3. Where it is drawn
`HollowLayerParams` gets `std::optional<InfillLattice>` (anchor, s, r, braces). Two passes per chunk:
1. **Support filter on the cavity grid**, bottom to top (inherently sequential in Z, parallel over rows within a
   z cell). A cell is a lattice candidate when its center is inside the lattice and it is a cavity cell outside every
   hole/channel cylinder. A candidate is kept when any of the 3×3 cells below it is solid (inside and not cavity)
   or a kept lattice cell. The previous z cell's mask is carried from chunk to chunk. Candidates are tested with the
   strut radius enlarged by half a cell diagonal so thin struts are never lost between cell centers.
2. **Pixels**: in the existing clearing step, a cavity pixel stays lit when its cell is a kept lattice cell and the
   pixel itself is inside the lattice (exact radius); hole pixels are cleared afterwards as today, so holes always
   cut. Coverage AA of the strut edges is not attempted (the cavity edges are not antialiased either).

Kept lattice cells count as solid in the union-find, so trapped resin volumes stay right. Pillars and braces are
thin lines and cannot close a pocket, so the lattice never creates a closed cavity by itself.

**Alternative considered:** checking support in pixels (exact) instead of cells. Rejected: it would need a sequential
bottom-up pass over full-resolution layers; on the cell grid it is ~10× cheaper and one cell (0.1 mm) of tolerance is
far below the strut size.

### D4. Coarse checks
The background trapped resin check and the island check call the same `hollowLayers` with the model's infill, so the
lattice is included automatically. On the coarse trapped check grid (cells up to 0.5 mm) a 1.2 mm strut is 2–3 cells;
candidates use the enlarged radius from D3, so struts stay continuous.

### D5. UI
Hollow panel: an "Infill" group below the wall thickness, visible while Hollow is on: switch, Cell size, Strut
diameter, Cross braces, then "≈ N % of the cavity". Edits go through `HollowController` → `Scene::setHollow` with a
gesture key per field (one undo step per edit, spin boxes and sliders as for the wall).

### D6. Performance
The filter is O(cells) per hollowed model with a few operations per cell; the pixel test only runs on cavity pixels.
Budget: the default infill adds at most 25 % to the hollowed slice of the benchmark model; the hollowing benchmark gets
a variant with infill.

## Risks / Trade-offs

- **Lattice above a bottom hole is dropped** (filter): the ceiling above the hole gets less support there. Accepted;
  the island check shows what is left.
- **Struts near the wall at shallow angles** may leave thin slivers; they are supported by the filter or dropped.
- **Lattice aligned with the plate**, not the model: after a rotation the pillars stay vertical (needed for printing).
