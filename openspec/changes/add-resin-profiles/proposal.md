# Proposal

## Why

Slicing needs the print parameters that depend on the resin: layer height, exposure times, bottom layers,
lift and retract motion, anti-aliasing. The user wants them as switchable resin profiles shown in the Slice
mode's right panel, where values can be changed on the fly without saving the profile, with a "best for"
list of printers so that the right resins come first. Like printer profiles, they should be exchangeable with
PrusaSlicer.

## What Changes

- **Resin profiles**: name, vendor, material type, colour, notes, **best for** (a list of printer names),
  layer height, anti-aliasing level, bottom layers (count, exposure, light-off delay, lift height and
  speed), normal layers (exposure, light-off delay, lift height and speed), retract speed, transition
  layers.
- **Built-in profile** (read-only): "Generic Standard Resin @ Mono 4K 0.05" with conservative values;
  user profiles as versioned JSON files next to the printer profiles (`profiles/resins/`).
- **Slice mode becomes available.** Its right panel shows the current resin as a drop-down (resins whose
  "best for" contains the current printer first, then the others), the resin's parameters, and a hint when
  the resin is not tuned for the current printer.
- **On-the-fly edits**: changing a value applies to the session without touching the profile file; changed
  fields are marked and the profile shows "modified". *Save* (user profiles), *Save as…* and *Reset* resolve
  the edits. Unsaved edits survive a restart.
- **Profile actions** in the panel's menu: Delete, Import PrusaSlicer…, Export PrusaSlicer….
- **PrusaSlicer compatibility**: import SLA materials (single exported config or bundle `[sla_material:…]`
  sections with `inherits`), including the `KEY=VALUE` lines PrusaSlicer's Anycubic profiles keep in
  `material_notes` (lift distance/speed, retract speed, delay, anti-aliasing); `compatible_printers` names
  become "best for". Export writes an SLA material INI.

## Non-goals

- Slicing, layer preview and file export (next changes); the parameters are stored and edited only.
- Evaluating PrusaSlicer's `compatible_printers_condition` expressions (reported as ignored).
- A third "print profile" level (decided: two levels, printer + resin).
- Resin cost and volume accounting (later, together with slicing statistics).
- An online resin database.

## Capabilities

### New Capabilities
- `resin-profiles`: built-in and user resin profiles, the Slice panel (selection, best-for ordering,
  on-the-fly edits, save/save as/reset, delete), persistence, PrusaSlicer import/export.

### Modified Capabilities
- `workspace-modes`: the Slice mode is available; its panel works without models.

## Impact

- `src/core`: `resin.hpp` (profile, validation, best-for match), resin import/export in `prusa_ini`.
- `src/settings`: the profile store generalized to printers and resins (shared JSON/file handling);
  current resin id and unsaved edits in the settings file.
- `src/app`: `ResinController` (QML `Resins`), `qml/SlicePanel.qml`; mode bar enables Slice.
- New GUI self-test for the Slice panel.
