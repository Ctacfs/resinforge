# Design

## Context

`.pwma` 516 (UVtools `AnycubicFile`): the header has one lift height/speed and retract speed plus `AdvancedMode`
(TSMC on/off); the EXTRA table has, for bottom and normal layers: lift count (2), lift height 1, lift speed 1, retract
speed 2, lift height 2, lift speed 2, retract speed 1. UVtools sets the header and per-layer lift height to height 1 +
height 2 and `AdvancedMode = 1` when a second stage is used; the format has no retract distances (UVtools' retract
heights mirror the lift stages). On reading, UVtools resets the EXTRA values to the header ones when
`AdvancedMode == 0`.

The previous change (`add-unsupported-options`) put the list of unsupported resin options in the printer profile but
kept "what the printer uses instead" in a table in the code (`resinFieldFallback`). The user's rule: everything about
how the printer runs — blocked resin options and changed behaviour included — is described in the printer profile.

## Decisions

### D1. Resin fields
New number fields (field table → UI, JSON, validation): `bottomLift2HeightMm`, `normalLift2HeightMm` (0–30 mm, 0 = one
stage), `bottomLift2SpeedMmS`, `normalLift2SpeedMmS`, `bottomRetractSpeedMmS`, `bottomRetract2SpeedMmS`,
`retract2SpeedMmS` (0.1–20 mm/s), `bottomRetract2HeightMm`, `normalRetract2HeightMm` (0–60 mm). The existing lift
heights/speeds are stage 1; `retractSpeedMmS` is the normal fast retract. Missing in a file: second lift heights 0,
new retract speeds = `retractSpeedMmS`, retract heights 2 = the first lift height of the group (the movement of today).

### D2. Movement and time
Per group: total T = h1 + h2. Up: h1 at v1, then h2 at v2. Down: (T − s) at the fast retract speed r1, then s at the
slow retract speed r2, where s = min(retract height 2, T). Time per layer = exposure + light-off + h1/v1 + h2/v2 +
(T − s)/r1 + s/r2. With h2 = 0 and r2 = r1 this equals today's estimate.

### D3. Replacements in the printer profile
`PrinterProfile::unsupportedResinFields` becomes `std::map<std::string, std::string>`: resin field key → the resin
field the printer uses instead, or "" when it uses nothing we know (the value then stays in the estimate as entered).
JSON: an object `{"bottomLightOffS": "normalLightOffS"}`; an array (written by the previous change, never released)
loads with empty replacements. PrusaSlicer INI extension line: `key:replacement` items. `printerAdjusted` applies the
profile's replacements; `resinFieldFallback` in core becomes `suggestedResinReplacement`, used only to pre-fill the
manager's choice when an option is ticked. Built-in Photon Mono 4K: `bottomLightOffS → normalLightOffS`,
`bottomRetract2HeightMm → bottomLiftHeightMm`, `normalRetract2HeightMm → normalLiftHeightMm` (s = h1: the platform
comes back h2 fast, then h1 slow — the mirror of the lift).

### D4. File mapping (516)
Header and layer definitions: lift height = h1 + h2, lift speed = v1, retract speed = r1 (per group in the layer
definitions). EXTRA per group: `{2, h1, v1, r2, h2, v2, r1}` — each stage carries the retract speed of its stretch:
stage 1 (nearest the vat, retracted last) the slow speed (UVtools' "retract speed 2", offset 3), stage 2 the fast one
(UVtools' "retract speed 1", shown as the retract speed; offset 6). The reader maps them back (round-trip test). `AdvancedMode = 1` when either group has h2 > 0. The file cannot carry retract
heights 2; the printer profile says so (D3). 515: no EXTRA table; header lift height = h1 + h2 at v1.

### D5. UI
Bottom layers and Normal layers: Exposure, Light-off delay, Lift height, Lift speed, Lift height 2, Lift speed 2,
Retract speed, Retract height 2, Retract speed 2. Lift speed 2 is dimmed (still editable) while Lift height 2 is 0,
with a tooltip "used when Lift height 2 is set". The Motion section is removed. Printer manager: a ticked option shows
a "uses instead" combo (other resin options + "nothing"), pre-filled with the suggestion; built-in profiles read-only.
Tooltip in the Slice panel: "<printer> does not support this option. It uses the <replacement label> instead."

## Risks / Trade-offs

- Whether the Mono 4K firmware follows the EXTRA table and mirrors the lift is not documented; the user checks it on
  the printer. Any difference is an edit of the built-in printer profile, not of the code.
- The map changes the JSON shape introduced by the still-open previous PR; the array form keeps loading, so profiles
  saved while testing it stay usable.
