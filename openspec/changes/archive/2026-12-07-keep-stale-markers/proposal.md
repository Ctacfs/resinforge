# Proposal

## Why

Island markers (Supports mode) and closed-cavity markers (Hollow mode) disappear for one to three seconds after
every change while the background check runs. Placing supports island by island, the target vanishes after each
click and there is nothing to look at until the result comes back.

## What Changes

- While a check is pending or running, the last result stays: markers are drawn grey, the list is dimmed and the
  summary says "updating…". The new result replaces it when it arrives.
- Markers are anchored to the model they belong to (an island on a support or the raft to the nearest model; a
  cavity to its model), so stale markers move with the model when it is moved, rotated or scaled meanwhile.
- Markers of removed models (and cavity markers of models whose Hollow was turned off) are dropped at once.
- Turning Islands / Trapped resin off or leaving the mode still hides everything.

## Capabilities

### New Capabilities

### Modified Capabilities
- `support-islands`: Automatic check — the last result stays (greyed) while a new one is computed.
- `hollowing`: Trapped resin check — same for closed cavities.

## Impact

- Core: `markers.hpp` (anchoring a world point to a model, world position with the current transform), tests.
- App: `IslandController` / `HollowController` keep anchors per result and expose `stale` and `markerPositions()`;
  renderer draws stale markers grey; Support and Hollow panels dim the list; self-tests.
