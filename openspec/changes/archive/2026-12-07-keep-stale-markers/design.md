# Design

## Context

Both checks keep their last result already; the viewport hid the markers and the panels hid the list whenever the
result was not for the current scene (`checked == false`).

## Decisions

### D1. Stale = not checked, result not empty
`stale()` is `!checked && !results.empty()`. Markers are shown when the check is enabled and the result is current or
stale; the renderer colors them grey (0.6) instead of red while stale. The marker pipeline is opaque, so "greyed"
is a color, not transparency.

### D2. Anchoring
When a job starts it snapshots the models' world transforms (`AnchorFrame`: id, transform with bounds). When the
result arrives, each marker is stored as (model id, point in model coordinates): cavities use their slice tag (the
model id); islands go to the model whose world bounds are nearest to the island center (an island on a support or
the raft is right below its model). Positions are computed every frame from the current transforms; a marker
whose model is gone (or, for cavities, no longer hollowed) is skipped. "Show this island/cavity" frames the current
position.

### D3. Scope
The list text (layer, height, area, volume) is not recomputed for a moved model; it is dimmed as stale and updated
by the new result about a second later.

## Risks / Trade-offs

- An island between two models could be anchored to the wrong one; it only matters while stale and is corrected by
  the next result.
