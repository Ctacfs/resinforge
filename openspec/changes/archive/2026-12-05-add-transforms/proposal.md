# Proposal

## Why

Today a model can only be looked at: it is auto-centered on the plate at load time and cannot be
moved, rotated or scaled. Orienting and sizing a model is the first real preparation step before
supports and slicing, and inch-based STL files (common on model sites) currently show up 25.4×
too small with no way to fix them.

The UI also needs a structure that the next steps (supports, slicing) can plug into. Following the
familiar ChituBox concept, the window gets a mode bar — Transform, Supports, Slice — where each mode
shows its own side panel and tools.

## What Changes

- **Mode bar** at the top of the window: Transform / Supports / Slice. Transform is functional;
  Supports and Slice are visible but disabled placeholders until their changes land.
- **Transform panel** (right side, Transform mode) with three collapsible sections:
  - **Move**: absolute plate coordinates (X/Y of the model's footprint center relative to the plate
    center, Z elevation), "Center" and "Drop to plate" buttons, "Keep on plate" (on by default).
  - **Rotate**: X/Y/Z angles relative to the base state, quick −/+ buttons per axis that rotate
    around the plate axes by a configurable step (default 90°, presets 90/45/15).
  - **Scale**: per-axis percent and size in mm, proportional lock (on by default), model units
    (mm / inch / cm).
  - **Apply** makes the current orientation and scale the new base state (rotation fields go back to
    0°, scale to 100%); **Reset** returns to the base state. Position is absolute and is not reset.
- **Undo / redo** (Ctrl+Z, Ctrl+Shift+Z / Ctrl+Y) for every transform action, including Apply,
  Reset and unit changes.
- **Build volume check**: a model that leaves the printer's build volume is tinted red and the panel
  shows a warning.
- **Model units**: a default import unit in Preferences (new "Import" section) and an unobtrusive
  hint when a model looks like it was exported in inches ("Looks like inches — scale ×25.4?").
- Transforms are applied on the GPU through a model matrix; vertex data is never re-uploaded or
  rewritten while editing, so large models stay responsive.

## Capabilities

### New Capabilities
- `workspace-modes`: the mode bar and per-mode panels.
- `model-transform`: moving, rotating and scaling the model, Apply/Reset, units, undo/redo, build
  volume check.

### Modified Capabilities
- `model-import`: STL import no longer assumes millimeters unconditionally (default unit, inch hint).
- `viewport`: the model is shown with its current transform; out-of-volume tint; picking and
  "fit to view" use the transformed model.
- `preferences`: new "Import" section with the default model unit.

## Non-goals

- Viewport gizmo (drag handles for move/rotate/scale) — a separate follow-up change.
- Multiple models on the plate (selection, duplicate, auto-arrange) — the next change; this one
  keeps a single model but stores placement separately from the mesh so a list is easy to add.
- "Lay face on plate" (pick a face to put down), mirror, auto-orientation.
- Moving the model with the SpaceMouse (it keeps controlling the camera only).
- Writing transformed meshes to disk (export arrives with slicing).

## Network policy

No networking is involved.

## Impact

- `src/core`: new double-precision transform math, placement composition, Euler decomposition,
  parallel world-bounds computation, build-volume check, undo history — all Qt-free and unit-tested.
- `src/app`: model matrix in the renderer and picking, a `TransformController` exposed to QML, new
  QML for the mode bar and Transform panel, units hint banner.
- `src/settings`: `import/defaultUnit` key.
- Tests: core unit tests, a bounds benchmark, a GUI smoke test for the Transform panel.
