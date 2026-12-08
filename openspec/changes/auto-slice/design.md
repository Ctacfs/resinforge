# Design

## Context

`SliceController` slices on `slice()`, keeps the result with a `Fingerprint` of its input (models, supports, printer
screen, layer height, anti-aliasing) and reports `outdated` when the current fingerprint differs. `IslandController`
runs its own debounced background slice in the Supports mode with `SliceController::makeInput()` and the same
fingerprint, and keeps its last `SliceResult` to re-run detection when only the minimum size changes. Resin fields
call `Resins.setField` when committed (NumberField: Enter or focus loss; combo boxes on activation).

**Goals:** a current result whenever the Slice mode is shown, without a click; no duplicate slicing between Supports
and Slice.

**Non-goals:** slicing outside the Slice mode (other than the island check), incremental per-layer re-slicing.

## Decisions

### D1. Auto mode
`SliceController::setAuto(bool)` is bound to "mode is slice". While on, a 300 ms single-shot timer starts whenever the
fingerprint differs from the result's (checked on the same signals that drive `outdated` today) and on entering the
mode; when it fires and the plate is not empty, it calls `slice()` (which cancels a running job). Fields commit only on
Enter/focus loss, so typing does not slice; the debounce merges quick button/spin changes. Exposure and motion edits
keep updating the statistics only.

### D2. Cancel and failure
A user cancel sets a `held` flag: no automatic slicing until the fingerprint changes again or the user clicks *Slice*
in the "Not sliced" row. Errors (empty plate) show the existing message; the empty plate is not sliced at all.

### D3. Sharing the result
Both controllers keep `shared_ptr<const SliceResult>` with its fingerprint. When a slice finishes in either, it offers
the result to the other (`adopt(result, fingerprint)`): the receiver takes it if it has no result with that fingerprint
and the fingerprint is still current. Entering Slice with an adopted, current result shows it at once (no job); the
island check skips slicing when the Slice result is current (as it already does for its own cached slice). The result
is immutable, so sharing needs no copies or locks.

### D4. UI
The panel's top row shows progress with *Cancel* while slicing, the statistics when current, or "Not sliced" with
*Slice* after a cancel/hold. *Export…* is disabled while slicing. The "outdated" label disappears from the Slice mode
(the result can only be outdated there while the debounce runs).

## Risks / Trade-offs

- Heavy plates (large hollowed models with lattice, many supports) take several seconds per slice; re-slicing on every
  committed change costs CPU while editing in the Slice mode. Commit-only triggering and the debounce keep it to one
  slice per edit, and a running slice is cancelled by the next one.
