# Proposal

## Why

Printer and resin profiles now describe the machine and the print parameters. The next step of the MVP is
the core of a slicer: turning the models on the plate into one anti-aliased greyscale image per layer, in
the background and fast, with a layer preview and the basic statistics (layers, print time, resin volume).
File export (`.pwmb`) builds on this and is the following change.

## What Changes

- **Slicing engine** (Qt-free core): for every layer, the cross-section of all placed models at the layer's
  mid-height, rasterized at the printer's resolution with nonzero winding (robust for overlapping models
  and nested shells), anti-aliased according to the resin's level, using all CPU cores. Layers are stored
  compressed (run-length) in memory.
- **Slice action** in the Slice panel: *Slice* button with progress and *Cancel*; runs in a worker, the UI
  stays responsive. The result is marked outdated when models, printer or the layer-affecting resin values
  change (one click re-slices).
- **Layer preview**: after slicing, a layer slider and a 2D view of the selected layer's image (zoom, pan,
  pixel-exact at high zoom), plus the layer number, height and exposed area.
- **Statistics**: layer count, total height, estimated print time (exposure, light-off delays, lift and
  retract motion for bottom/transition/normal layers), resin volume (from pixel coverage) and the largest
  layer area.

## Non-goals

- Export to `.pwmb` or other formats (next change) and "Open in UVtools".
- Supports, hollowing, islands detection, suction-cup detection.
- Showing the sliced layer as a clipping plane in the 3D viewport (later).
- GPU rasterization (CPU first; revisit only if the budget is missed).
- Resin cost.

## Capabilities

### New Capabilities
- `slicing`: layer rasterization, slicing job (progress, cancel, outdated state), layer preview, statistics.

### Modified Capabilities
- None (the Slice panel gains a section; `resin-profiles` requirements are unchanged).

## Impact

- `src/core`: `slicer.hpp` (layer planning, triangle bucketing, scanline rasterizer with coverage AA),
  `layerimage.hpp` (RLE greyscale layers), `printstats.hpp`; unit tests and a benchmark.
- `src/app`: `SliceController` (QML `Slicing`), layer image provider / preview item, Slice panel section.
- New GUI self-test for slicing and the preview; performance notes in `docs/perf/`.
