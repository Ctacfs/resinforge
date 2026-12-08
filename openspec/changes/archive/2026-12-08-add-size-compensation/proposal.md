# Proposal

## Why

Resin prints are not exactly the size of the model: the first layers are over-exposed and spread on the plate
("elephant foot"), and every resin cures slightly beyond (or short of) the lit pixels, so outer sizes come out larger
and holes smaller. For functional parts the user needs to correct both before the first real print, without leaving
the app for UVtools.

## What Changes

- **XY compensation** in the resin profile (mm, −0.50…+0.50, default 0): every layer's solid grows (positive) or shrinks
  (negative) by this distance perpendicular to its outline, so outer sizes and holes change in opposite directions.
- **Elephant foot compensation** in the resin profile (mm, 0…1.00, default 0): the bottom layers (the resin's bottom
  layer count) shrink by this distance in addition to the XY compensation.
- Both are exact Euclidean offsets of the layer outline (rounded corners), anti-aliased like the outline itself,
  applied to everything in a layer (models, supports, raft); drain holes are cut afterwards and keep their size.
- Edits outdate the slice (automatic re-slice in the Slice mode) and are part of the project's resin checksum; with
  both at 0 slicing is unchanged and costs nothing extra.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `resin-profiles`: Resin profile contents (two fields).
- `slicing`: Layer rasterization (offset outlines), Slicing performance (budget with compensation).

## Impact

- `core::ResinProfile` (fields, validation, JSON, field table → UI), `core::SliceInput` (offsets), slicer rasterizer
  (offset band), `SliceController` fingerprint.
- Tests: core (offset widths against the analytic size of a box and a hole, bottom layers only for the elephant foot,
  zero = unchanged image), benchmark; GUI slice self-test (field edits re-slice and change the layer area).
