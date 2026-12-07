# Hollowing performance (reference machine: Ryzen 5 7500F, 12 threads)

Measured by `HollowPerf.BenchmarkModel` (`tests/core`) and `gui.hollow`, release build. Benchmark model: 1 M-triangle
sphere, 50 mm, hollowed with a 2 mm wall and 4 drain holes, Mono 4K (3840 × 2400, 0.05 mm layers, AA 4).

| What | Measured | Budget |
|---|---|---|
| Slice, solid | 0.42–0.48 s | — |
| Slice, hollowed (incl. cavity, holes, trapped resin check) | 0.79–0.88 s | ≤ 2 × solid |
| Extra memory (distance and mask buffers of one hollowed model) | 104 MB | ≤ 150 MB |
| Slice, hollowed with the default infill (8 mm cell, 1.2 mm struts, braces) | 0.91 s (+10–12 %) | ≤ +25 % over hollowed |
| Coarse trapped resin check (0.1 mm pixels and layers) | 0.31–0.36 s | ≤ 1.5 s |
| Trapped resin check in the app (50 k-triangle 60 mm sphere, after the 1 s quiet period) | ~0.8 s | — |

- The cavity is computed on a grid of ~0.1 mm cells (3 × 3 pixels and 2 layers on the Mono 4K): an exact squared
  distance transform per grid layer (binary row sweep + lower envelope along columns, on the bounding box of inside
  cells), then a chunked pass along Z. Columns whose in-layer distance is already within the wall skip the Z pass
  (the 3D distance can only be smaller). Distances are stored as `uint16`; chunks are sized to the memory budget.
- Hollowed models are rasterized on their own and merged into the shared layers with a run-wise maximum; solid models,
  supports and rafts are rasterized together as before.
- Trapped resin: union-find over runs of empty grid cells (parallel run extraction per grid layer).
- Placing, dragging or removing a hole rebuilds only that model's hole cylinders (a few hundred triangles) and
  uploads no model vertices.
- Infill: lattice candidates are marked on the cavity grid (strut radius enlarged by half a cell diagonal), then a
  bottom-to-top support filter keeps the supported ones; it runs on strips of rows, one thread each, with a barrier per
  grid layer. Lattice pixels come from `latticeRow`: along a row the lattice is a union of periodic intervals, so a
  row costs O(width / cell) instead of a per-pixel test (the per-pixel version added ~50 %).
