# Design

## Context

`.pwma` 516 (UVtools `AnycubicFile`): the header has one lift height/speed and retract speed plus `AdvancedMode`
(TSMC on/off); the EXTRA table has, for bottom and normal layers: lift count (2), lift height 1, lift speed 1, retract
speed 2, lift height 2, lift speed 2, retract speed 1. UVtools sets header and per-layer lift height to height 1 +
height 2, `AdvancedMode = 1` when a second stage is used, and its retract heights mirror the lift stages (no retract
distances in the format). On reading, UVtools resets the EXTRA values to the header ones when `AdvancedMode == 0`.

## Decisions

### D1. Fields
New resin number fields (field table → UI, JSON, validation, unsupported options):
`bottomLift2HeightMm`, `bottomLift2SpeedMmS`, `normalLift2HeightMm`, `normalLift2SpeedMmS` (height 0–30 mm, 0 = off;
speed 0.1–20 mm/s), `bottomRetractSpeedMmS`, `bottomRetract2SpeedMmS`, `retract2SpeedMmS` (0.1–20 mm/s). The existing
`bottomLiftHeightMm`/`bottomLiftSpeedMmS`, `normalLiftHeightMm`/`normalLiftSpeedMmS` are stage 1 (slow, first),
`retractSpeedMmS` is the normal fast retract. Missing in a file: second heights 0, `bottomRetractSpeedMmS` and the
`*Retract2*` speeds = `retractSpeedMmS` (single stage, same movement as today).

### D2. Movement and time
Up: h1 at v1, then h2 at v2. Down: h2 at the fast retract speed, then h1 at the slow retract speed 2. Time per layer =
exposure + light-off + h1/v1 + h2/v2 + h2/r1 + h1/r2. With h2 = 0 and r2 = r1 this equals today's estimate exactly.

### D3. File mapping (516)
Header and layer definitions: lift height = h1 + h2, lift speed = v1, retract speed = r1 (normal group).
EXTRA: per group `{2, h1, v1, r1, h2, v2, r2}` in UVtools' field order (its names: retract speed 2 at offset 3,
retract speed 1 at offset 6 — mapped so that UVtools shows our fast retract as "retract speed" and the slow one as
"retract speed 2"; checked with a round trip through UVtools' field semantics in a unit test of our reader).
`AdvancedMode = 1` when either group has h2 > 0. 515: no EXTRA table; header lift height = h1 + h2 at v1 (the
format cannot express two stages; the panel does not mark this, since 516 is the default).

### D4. UI
Each section shows the stage-1 rows as today, then "Lift height 2", "Lift speed 2", then "Retract speed" and
"Retract speed 2". Lift speed 2 and Retract speed 2 are dimmed (still editable) while the section's lift height 2 is 0,
with a tooltip "used when Lift height 2 is set". The normal "Retract speed" moves from Motion into Normal layers.

## Risks / Trade-offs

- Whether the Mono 4K firmware follows the EXTRA table is not documented; the user checks it on the printer. If it
  does not, the built-in profile lists the second-stage fields as unsupported and `printerAdjusted` treats an
  unsupported second stage as absent (h2 = 0, slow retract = fast retract), a small follow-up.
