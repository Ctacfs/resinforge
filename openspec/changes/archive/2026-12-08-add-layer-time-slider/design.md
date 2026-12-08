# Design

## Context

`SlicePanel.qml` has a horizontal `Slider` bound to `Slicing.currentLayer` and a label from `Slicing.layerInfo()`; the
preview (`LayerPreview` in `Main.qml`) shows "Layer n / N z = … mm … mm²" at its bottom and takes ↑↓/PgUp/PgDn. The
viewport has `LayerRangeSlider.qml` (two handles, right edge, hidden while the preview is shown). The print time is
`core::printSeconds(resin, layers)`: per layer exposure + light-off + lift + retract.

**Goals:** one vertical layer control in the same place in both views; the time at which each layer is done.

**Non-goals:** linking the 3D clip to the previewed layer, a time scale on the slider, real printer timing quirks
(only the existing model).

## Decisions

### D1. One component, two modes
`LayerRangeSlider.qml` gets a `single` mode: one handle, `from` 0 to the sliced layer count − 1, bound to
`Slicing.currentLayer`; the label shows the layer number, its height and the elapsed time. `Main.qml` shows the range
mode over the 3D view and the single mode over the preview, in the same place (right edge, below where the cube is;
the cube stays hidden in the preview). The panel's horizontal slider and layer label go away; the panel keeps the
"3D view"/"Layers" toggle and the statistics.

### D2. Elapsed time
`core::elapsedSeconds(resin, layers)` returns the time at the end of each layer (prefix sums of the same per-layer
time `printSeconds` uses; `printSeconds` becomes its last element). `SliceController` keeps the vector with the
statistics and recomputes it when they change (resin edits), so `layerInfo(i)` adds `elapsedS` and `totalS` without
per-call work. Shown as "after 1 h 12 min of 2 h 43 min" (minutes, seconds under a minute).

### D3. Input
The slider takes the wheel (one layer per notch) and drags; the preview keeps ↑↓ PgUp PgDn and its wheel zoom. Focus
stays on the preview so the keys keep working after using the slider.

## Risks / Trade-offs

- The time is an estimate (as the print time): real printers add homing and per-layer overheads; it is labeled
  "after", not as a clock time.
