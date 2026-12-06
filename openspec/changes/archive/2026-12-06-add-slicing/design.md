# Design

## Context

Models are shared meshes with per-object placements (`core/scene`, `core/placement`; mesh data is never
modified). Printer (`core/printer`) gives resolution and screen size; the resin (`core/resin`) gives layer
height, anti-aliasing and timing. The UI thread must never do heavy work.

## Decisions

### D1. Input snapshot
At *Slice*, the controller copies a `SliceInput`: for each object a `shared_ptr<const Mesh>` plus its world
transform (linear 3×3 + translation, double), the printer and the effective resin. The worker never touches
the scene, so the user can keep editing (the result then becomes outdated).

### D2. Triangle preparation
Transform all vertices to world space into one float array (parallel over objects/chunks), compute each
triangle's Z range and sort triangle indices into per-layer buckets by the first layer they reach (counting
sort). Triangles below 0 are clipped by the layer range; degenerate (flat in Z) triangles are skipped — they
never cross a layer's mid-plane. Memory: ~36 B/triangle transformed + 4 B index.

### D3. Per-layer rasterization (scanline, nonzero winding, coverage AA)
Layers are distributed to a thread pool (`std::thread` × hardware threads; dynamic work stealing by an
atomic layer counter). Each thread keeps an active-triangle list it advances as layers increase (worker
handles a contiguous block of layers so the active list stays incremental).

For a layer at height z, each active triangle crossing z yields an oriented segment in plate XY (orientation
from the triangle normal's projection, so the winding direction is consistent). Segments are converted to
pixel space. For each of S sub-rows per pixel row (S = anti-aliasing level, 1 for no AA), the crossing x of
every segment with the sub-row's center line is collected with its direction (+1/−1); crossings sorted by x;
walking them accumulates the winding number, and spans with nonzero winding are accumulated into a float
coverage row with exact fractional coverage at the span ends. Row coverage = sum over sub-rows / S, then
quantized to 0–255 (AA 1: threshold at 0.5 of the single centre sample, i.e. 0 or 255).

Segments are bucketed by pixel row (min/max y) so each row only visits its segments. Cost ≈ O(segments ×
rows they span × S + lit spans).

### D4. Layer storage: RLE
Each layer is stored as runs of (value, length) over the row-major image (`LayerImage`: vector of
uint8 value + uint32 length pairs, plus lit-coverage sum and bounding box). A typical 4K layer with a few
objects takes a few KB–100 KB; the 300 MB budget covers thousands of layers. Decoding a layer for preview is
~2 ms. The future `.pwmb` writer re-encodes from these runs.

### D5. Job, progress, cancellation
`SliceController` (QML `Slicing`) owns one job at a time: a `std::jthread` running the slicer with a
`std::stop_token` checked per row block; progress = layers done / total, reported through an atomic polled
by a 50 ms timer on the GUI thread (no signal storm). Results are swapped in on completion only. A
generation counter on the scene/printer/resin decides "outdated": layer-affecting changes (geometry,
placements, printer resolution/size, layer height, AA) mark it outdated; other resin changes recompute only
the statistics.

### D6. Preview
`LayerPreviewItem` (QQuickPaintedItem is too slow for 4K; use a `QQuickItem` with a `QSGSimpleTextureNode`):
decode the selected layer into a `QImage` (Format_Grayscale8) on a worker (or synchronously when < 5 ms),
upload as a texture with nearest filtering, draw with zoom/pan transform and the plate outline. It sits in
the center column above the 3D view and is shown while "Layer preview" is active.

### D7. Statistics
`core/printstats`: per-layer exposure (bottom for i < bottomLayers; transition layers interpolate linearly
from bottom to normal exposure; then normal), light-off delay, lift time = lift height / lift speed,
retract time = lift height / retract speed (bottom motion values for bottom layers). Volume from the
coverage sums. Recomputed instantly on resin edits.

## Risks / Trade-offs

- Non-manifold or self-intersecting meshes: nonzero winding is the most forgiving rule; open meshes may
  produce streaks on rows where a crossing is missing. Mitigation: crossings are paired per row only through
  the winding sum, and rows with an odd unmatched crossing do not leak beyond the mesh's own x extent.
  Mesh repair stays a non-goal.
- CPU budget: if 10 s is missed, profile; options are SIMD in the crossing loop, coarser triangle buckets,
  or a GPU path later.
- Memory for 16K screens (15360 × 8640): RLE keeps it bounded; the transformed vertex array is the larger
  cost for very big meshes (~36 MB per million triangles).
