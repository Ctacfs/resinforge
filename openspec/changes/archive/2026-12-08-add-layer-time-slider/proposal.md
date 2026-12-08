# Proposal

## Why

The layer preview has its own horizontal slider in the Slice panel, while the 3D view has the vertical layer slider on
the right edge: two different controls for the same idea, and the horizontal one is short and far from the image. The
preview also says nothing about time: to know when a layer will be printed (to check a detail mid-print, or to plan
around the night) one has to compute it by hand.

## What Changes

- **One layer slider**: while the layer preview is shown, the vertical slider on the viewport's right edge becomes the
  preview's layer slider (one handle, the sliced layers); the horizontal slider and its label in the Slice panel are
  removed. Arrow keys, PgUp/PgDn and the wheel over the slider keep stepping layers; the wheel over the image keeps
  zooming.
- **Time to a layer**: the slider's label and the preview's info line show when the shown layer is finished
  ("after 1 h 12 min of 2 h 43 min"), from the same timing model as the print time estimate, updated on resin edits.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `slicing`: Layer preview (slider on the viewport's edge, time to the layer), Print statistics (per-layer elapsed time).
- `viewport`: Layer range slider (single-handle mode for the layer preview).

## Impact

- `src/core/printstats` (`elapsedSeconds`), tests.
- `SliceController::layerInfo` (elapsed and total seconds).
- `qml/LayerRangeSlider.qml` (single-handle mode), `Main.qml`, `SlicePanel.qml` (slider removed).
- Self-tests (`--self-test-slice` uses the slider), README, CLAUDE.md.
