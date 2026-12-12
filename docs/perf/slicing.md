# Slicing performance

Reference machine: Ryzen 5 7500F (6 cores / 12 threads), release build.

Benchmark: `resintinker_core_tests --gtest_filter=SlicerPerf.*` — UV sphere with 1 M triangles, Ø 50 mm,
0.05 mm layers (1000 layers), Anycubic Photon Mono 4K (3840 × 2400), anti-aliasing ×4.

| Date | Time | Layer memory | Budget |
|---|---|---|---|
| 2026-12-06 | 0.42 s | 48.3 MB | ≤ 10 s, ≤ 300 MB |

Notes:
- Vertices are transformed once in parallel; triangles are bucketed by their first layer, and each worker
  takes contiguous chunks of layers so its active-triangle list advances incrementally.
- Per layer: segments → sub-row active edge sweep (S = AA level sub-rows), nonzero winding, exact
  horizontal coverage; only the touched x range of each row is quantized and RLE-encoded.
- Layers are stored as (value, length) runs; an anti-aliased sphere layer is ~50 KB.
