# Proposal

## Why

A hollowed model's cavity ceiling is an island: without something inside, it needs supports in the cavity, which
cannot be removed. The user wants a configurable lattice inside the cavity that holds the ceiling, is self-supporting
and does not split the cavity into closed pockets (every pocket would need its own drain hole). The user chose
vertical pillars with 45° cross braces as the first pattern; a gyroid may follow later.

## What Changes

- Per hollowed model, a new **Infill** section in the Hollow panel: switch (off by default), cell size (default 8 mm,
  3–30 mm), strut diameter (default 1.2 mm, 0.5–5 mm), cross braces on/off (off: pillars only), and an estimate of the
  share of the cavity volume the lattice fills. Undoable, stored in projects, marks the slice outdated.
- **Slicing**: the lattice is added inside the cavity in the layers (like the cavity itself, no mesh): vertical
  pillars on a square grid aligned with the plate axes and anchored to the model, plus X braces at 45° in the
  vertical planes between neighbouring pillars. Lattice pieces that would hang in the air (for example above a drain
  hole that cut a pillar) are dropped, so the lattice never adds islands. Drain holes and channels cut through the
  lattice. The lattice joins the wall.
- The island check, the trapped resin check, resin volume and print time include the lattice.
- Not included: a 3D (semi-transparent) preview of the cavity and the lattice (recorded as the next TODO), other
  patterns, per-region density.

## Capabilities

### New Capabilities
(none)

### Modified Capabilities
- `hollowing`: infill settings, infill in slices, performance budget with infill.
- `project-files`: hollowing in projects stores the infill settings.

## Impact

- `src/core/hollow.{hpp,cpp}`: `InfillSettings` in `HollowState`; lattice in `hollowLayers`.
- `src/core/slicer.cpp`: passes the infill and the model anchor to the hollow step.
- `src/project`: JSON keys for the infill.
- `src/app/hollowcontroller.*`, `qml/HollowPanel.qml`: Infill section.
- Self-test, benchmark, docs.
