# Proposal

## Why

Peeling a layer off the FEP is the riskiest moment of a print: lifting slowly while the layer separates and fast
afterwards saves time without tearing details off; coming back fast and slowing down near the vat avoids pushing
resin into the layer. ChituBox calls this two-stage motion (TSMC). The `.pwma` 516 file the Mono 4K uses has a table
for it (EXTRA + the "advanced mode" flag), which ResinForge currently writes with the second stage off.

## What Changes

- **Resin profile**: a second lift stage for the bottom and the normal layers (height and speed; height 0 = one stage,
  the default) and a second retract speed for each group (the slow approach to the vat). The existing lift height and
  speed become the first, slow stage; the existing retract speed becomes the fast retract of the normal layers, with
  a bottom retract speed added for the bottom layers. Older profiles load as single-stage (second height 0, the new
  speeds equal to the existing ones).
- **Retract distances mirror the lift**: the platform comes back the second-stage distance at the fast retract speed,
  then the first-stage distance at the slow one (the `.pwma` format stores only retract speeds).
- **Slice panel**: the Bottom layers and Normal layers sections gain "Lift height 2", "Lift speed 2", "Retract speed"
  and "Retract speed 2"; the second-stage fields are dimmed while the second height is 0.
- **Print time** counts both stages up and down.
- **Export**: version 516 writes the EXTRA table with both stages and sets advanced mode when any second stage is used;
  the header and layer definitions carry the total lift height, as UVtools does. Version 515 (no EXTRA table) writes
  the total height at the first-stage speed.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `resin-profiles`: Resin profile contents (two-stage lift and retract fields).
- `slicing`: Print statistics (two-stage movement times).
- `file-export`: Anycubic PWMA file (two-stage EXTRA table, advanced mode).

## Impact

- `core::ResinProfile` and its field table (UI, JSON, validation, unsupported options), `printstats` (movement time),
  `formats/anycubic` writer and reader, `SlicePanel.qml` rows, `docs/formats/anycubic.md`.
- Tests: core (time per stage, single-stage = today's numbers, `.pwma` round trip of the EXTRA table and the flag,
  old profile files), GUI slice self-test (fields, export read back).
- To verify on the printer: the Mono 4K firmware honours the 516 EXTRA table (UVtools writes it; if the firmware
  ignores it, the second-stage fields can be listed as unsupported for the built-in profile).
