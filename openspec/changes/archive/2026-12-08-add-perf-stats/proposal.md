# Proposal

## Why

The performance overlay (F12) shows only viewport numbers, while the heavy work of the app (slicing, hollowing) and
its memory use stay invisible without external tools. Numeric fields step with the mouse wheel and the arrow keys,
which is not obvious to people who do not use the wheel on fields.

## What Changes

- **Performance overlay** adds: the last slice (time and layers), the app's resident memory, its CPU time and current
  CPU load (share of all cores), and the GPU time of the last frame with the GPU load (share of the last second), when
  the graphics API reports GPU timestamps ("—" otherwise). The process numbers are sampled once per second only while
  the overlay is shown.
- **Step arrows** (▲/▼) on every numeric field that steps with the wheel: a click steps once, holding repeats.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `viewport`: Performance overlay (new numbers).
- `model-transform`: Field input (step arrows; the same field is used by all numeric parameters).

## Impact

- New `ProcessStats` (QML element, Qt Core; per-OS memory/CPU queries), GPU timestamps enabled on the window,
  `ViewportRenderer` reads the last completed GPU time; `PerfOverlay.qml`, `NumberField.qml`.
- Tests: core-free; self-test checks the overlay numbers and an arrow click.
