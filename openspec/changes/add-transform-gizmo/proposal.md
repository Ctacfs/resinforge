# Proposal

## Why

Moving, rotating and scaling a model currently means typing numbers or pressing step buttons. For
quickly orienting a model on the plate, users expect to grab it in the viewport and drag, as in every
slicer and CAD tool. A gizmo makes that direct while keeping the exact fields for precision.

## What Changes

- A toggle button in the header of each Transform section (Move, Rotate, Scale) shows a gizmo of that
  kind on the selected model; at most one is active. Shortcuts G / R / S toggle them, Esc turns them off.
- Move gizmo: axis arrows (move along X/Y/Z), plane squares (move in XY/XZ/YZ); dragging the model body
  moves it on the plate (XY).
- Rotate gizmo: rings around the plate X/Y/Z axes and an outer ring around the view axis.
- Scale gizmo: per-axis cubes and a center handle for uniform scale; with "Proportional" on, every handle
  scales uniformly.
- Hovered handles are highlighted; during a drag the current change is shown next to the cursor
  ("+12.4 mm", "45°", "120 %").
- Ctrl while dragging snaps: 1 mm, the rotation step from the panel, 5 %.
- One drag is one undo step; Esc or the right button during a drag cancels it.
- The panel fields follow the drag live; "Keep on plate" and the build volume check apply as with typed
  values. Mouse and SpaceMouse navigation keep working.

## Non-goals

- Gizmo for several selected models (group transform).
- Rotation or scaling around an arbitrary point (always the model's footprint center / bounding box).
- Typing values during a drag (Blender's "G X 10").
- Gizmos in other modes.

## Capabilities

### New Capabilities

- `transform-gizmo`: interactive move / rotate / scale handles in the viewport.

### Modified Capabilities

- `model-transform`: the section headers carry the gizmo toggles; undo covers drags.

## Impact

- `src/core`: Qt-free gizmo geometry, hit testing and drag math (`gizmo.hpp`), rotation about an arbitrary
  world axis in `Placement`, gesture merging and cancel in `History`.
- `src/app`: gizmo rendering (overlay pass in the renderer), mouse handling in `ViewportItem`, gizmo mode
  in `TransformController`, header toggles and the value label in QML.
