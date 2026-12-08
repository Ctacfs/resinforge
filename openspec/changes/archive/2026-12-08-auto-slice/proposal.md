# Proposal

## Why

Slicing takes about a second for typical models, yet the Slice mode still waits for a click on *Slice* and shows an
outdated result after every relevant change until the user slices again. The Supports mode's island check already
slices the same plate with the same settings in the background, and that work is thrown away when the user switches
to Slice.

## What Changes

- **Automatic slicing in the Slice mode**: entering the mode slices when there is no current result; while in the mode,
  changes that outdate the result (models, printer, layer height, anti-aliasing) re-slice after the value is committed
  (Enter or leaving the field; lists and buttons at once), with a short debounce so several quick changes slice once.
  The *Slice* button goes away; progress and *Cancel* stay. After a cancel, or when slicing failed, the panel says
  "Not sliced" with a *Slice* button.
- **Export** is disabled while slicing ("Slicing…"); there is no outdated state left to block it in the Slice mode.
- **Shared slice result**: the island check and the Slice mode use the same result when it matches the current
  settings (same fingerprint): entering Slice right after the island check shows the layers at once, and the island
  check after slicing reuses the slice.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `slicing`: Slicing job (automatic slicing, Not sliced state).
- `file-export`: Export flow (disabled while slicing, no outdated state).
- `support-islands`: Automatic check (reuses the Slice mode's result and offers its own).

## Impact

- `SliceController` (auto mode, debounce, adopt a result), `IslandController` (hand over / take the result),
  `SlicePanel.qml`.
- Self-tests: slice (auto slicing, commit-triggered re-slice, cancel → Not sliced), support-editing (result shared).
- README, CLAUDE.md.
