## 1. Core

- [x] 1.1 `core/layerimage.hpp`: RLE greyscale layer (encode from rows, decode, coverage sum, bounding box); unit tests
- [x] 1.2 `core/slicer.hpp`: input snapshot, layer planning, world-space triangles, per-layer buckets, scanline rasterizer with nonzero winding and coverage AA, thread pool, progress and stop token; unit tests (cube, sphere area vs. analytic, overlapping models, nested shells, AA half-pixel, clipping at the screen edge, cancellation)
- [x] 1.3 `core/printstats.hpp`: time estimate and volume; unit tests
- [x] 1.4 Benchmark (1 M triangles, 1000 layers, Mono 4K, AA 4): time and memory; perf notes in `docs/perf/slicing.md`

## 2. App

- [ ] 2.1 `SliceController` (QML `Slicing`): start/cancel, progress, result, outdated tracking, statistics recomputed on resin edits
- [ ] 2.2 Slice panel section: Slice / Cancel button with progress, outdated notice, statistics, "Layer preview" toggle with layer slider
- [ ] 2.3 `LayerPreviewItem`: texture of the selected layer, zoom to cursor, pan, nearest filtering, plate outline, layer info

## 3. Verification

- [ ] 3.1 GUI self-test `--self-test-slice`: slice a generated model, check layer count and a layer's lit area against the analytic value, outdated after a move, cancel, preview shows a layer; screenshot; CTest `gui.slice`
- [ ] 3.2 Docs: README (slicing, preview, statistics), CLAUDE.md
- [ ] 3.3 Manual check with the user (together with PR #11)
