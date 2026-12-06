# Proposal

## Why

Supports can be placed and deleted, but not corrected: a misplaced tip has to be deleted and placed again, placed
supports cannot get new profile values, and the user has no help finding where supports are missing. Manual
supporting of miniatures needs quick correction (drag a tip, move a group with G as in Blender, re-apply a profile)
and feedback on what still needs support: overhangs on the model and islands — layer regions that start in the air.

## What Changes

- **Drag tips** (Edit tool): pressing on the tip of a selected support and dragging slides that end along the model
  surface; the stem rebuilds live. Drags elsewhere still orbit. One drag = one undo step; Esc/right button cancels.
- **G move** (both tools, with a selection): the selected supports follow the cursor by a common offset, each tip
  projected back onto the model surface; click/Enter confirms, Esc/right button cancels; one undo step. Free movement
  only (no axis constraints yet).
- **Apply to selected**: a button in the profile section applies the current (effective) profile values to the
  selected supports, one undo step. Profile fields keep editing the profile for new supports.
- **Overhang highlight**: downward model faces whose slope from the horizontal is below a threshold (default 45°,
  like PrusaSlicer's support threshold) are tinted in the Supports mode. On/off and the threshold are in the View block. Computed in the shader.
- **Island detection**: islands (connected regions of a layer that do not touch the previous layer) are found on a
  background slice of models + supports, automatically about 1 s after a change (on/off in the View block). Islands
  are shown as markers in the viewport and listed in the Supports panel; clicking a row centers the view on it.

## Capabilities

### New Capabilities
- `support-islands`: island detection, markers, list and automatic re-check.

### Modified Capabilities
- `supports`: Edit tool tip drag, G move, Apply to selected; history covers the new edits.
- `view-panel`: View block gets Overhangs (on/off, threshold) and Islands (on/off).

## Impact

- `src/core`: `islands.hpp` (run-based connected components on `LayerImage`s, overlap with the previous layer),
  scene ops `setSupports` (replace selected supports, gesture-aware) for drag/G/apply.
- `src/app`: `SupportController` drag/G state machine and Apply to selected; `IslandController` (QML `Islands`:
  debounced background slice + detection, cancel on change, results); viewport markers (overlay items) and overhang
  tint (mesh shader); View block rows; Supports panel island list.
- `src/settings`: view settings gain `overhangs`, `overhangAngle`, `islands`.
- Not included: axis constraints for G, auto-supports for islands, tree supports.
