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

## Support editing and islands (add-support-editing)

| What | Measured | Budget |
|---|---|---|
| Island check, 2 M-triangle sphere + 1,000 supports, Mono 4K, 0.05 mm, AA 4 (1,120 layers) | slice 817 ms + detection 17 ms | ≤ 3 s, detection < 0.5 s |
| Island detection, 1,000 layers of a 50 mm sphere | 4 ms | — |
| Island check in the app (50 k-triangle model, after the 1 s quiet period) | ~0.8 s | — |

- Detection works on the RLE runs (lit segments, union-find within a layer, two-pointer overlap with the previous
  layer), layers in parallel; no image is decoded.
- Overhang tint is computed in the mesh shader from a per-frame view-space up vector; changing the angle uploads no
  vertices (checked by `gui.support-editing`).
- Tip drag and G re-project tips with BVH ray casts against the owner model only and rebuild that model's support
  geometry (~5 ms for 1,000 supports, see above).

## Tree supports (add-tree-supports)

| What | Measured | Budget |
|---|---|---|
| 1,000 supports with 2,677 branches on a 2 M-triangle sphere: full build | 12.6–16.5 ms | — |
| One edit: plan a branch + resolve the support | 0.007 ms | — |
| One edit in the app: rebuild one 64-support chunk + the raft | 1.0 ms | < 5 ms |

- The app caches support geometry per 64-support chunk; an edit (drag, E, apply, selection change) rebuilds only the
  chunks whose supports or selection changed, and the renderer re-uploads only their meshes (GPU buffers are keyed
  by mesh). Moving the model, the plate settings or another model still rebuild everything (model-to-model checks).
- This also brings plain columns under the old ~5 ms full rebuild noted above.
- Branches add one BVH ray per branch (blocked-branch check) when a support is resolved.
