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
