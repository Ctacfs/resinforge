# Supports performance (reference machine: Ryzen 5 7500F)

Measured by `tests/core` benchmarks (`Bvh.PerfTwoMillionTriangles`, `Support.PerfThousandSupports`) and
`gui.supports`, release build:

| What | Result | Budget |
|---|---|---|
| BVH build, 2 M triangles (background worker) | ~410 ms | off the UI thread |
| Ray cast, 2 M triangles | ~1.2 µs | — |
| Geometry of 1,000 supports + raft (incl. model-to-model ray casts) | 4.1–4.8 ms, 192 k triangles | < 5 ms |
| Surface ray + support pick (1,000 supports) | ~20 µs | — |
| Placing one support in the app (click → scene + geometry) | ~0.6 ms (50 k-triangle model) | < 16 ms |

Support meshes are regenerated per model on change and uploaded as one vertex buffer per model and style;
model vertex buffers are never re-uploaded.

## View block (add-view-panel)

- Support geometry is built in parts (tips, stems, raft) so the View block can show/fade/hide them. Same triangles
  as before (96 + 96 per column). 1,000 supports on a 2 M-triangle model: 4.9–5.6 ms in five runs, vs 4.6–5.3 ms for
  the unsplit build measured on the same machine and day (the machine was slower than in the first measurement).
  This is at the < 5 ms budget; an incremental rebuild (only the changed support) is the planned fix if it matters.
- Orbit benchmark, 2 M triangles, release, OpenGL: 60.7 FPS opaque, 59.9 FPS with semi-transparent models
  (display refresh rate in both).
- Changing a category or the opacity: next frame, no vertex upload, no support geometry rebuild (checked by
  `gui.view`).
