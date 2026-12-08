# Proposal

## Why

Two gaps found in the manual check of `add-hole-tool`:
- Drain holes are cut only on models with Hollow on. A model whose STL already has a cavity (hollowed in another
  program or modelled hollow) cannot get holes.
- The hole depth is set by hand. When the wall is uneven or the hole is tilted, finding the depth that just reaches
  the cavity takes trial and error; too short leaves a closed cavity, too long cuts into the opposite wall.

## What Changes

- **Holes are cut on every model**, with or without Hollow. The "Hollow is off: holes are kept but not cut" notes go.
- **Depth mode per hole: Manual** (today's fixed depth) **or Through** (new): the depth is found automatically — the
  hole reaches until any point of its bottom disc touches the next surface inside the model: the inner wall of an STL
  cavity, or the cavity made by Hollow. An **Offset** (−10…+10 mm, default 0) moves the bottom from that point
  (positive: deeper, negative: shorter).
- The Drain holes section gets a **Depth: Manual / Through** choice and an **Offset** field for new holes (the Depth
  field is used by Manual); *Apply to selected* goes: the panel shows
  the active hole's values and changes apply to the selected holes at once; Manual/Through is a "Hole depth"
  subsection showing Depth or Offset (with a centered slider synced with the field).
- A Through hole updates its depth when it is moved or tilted, when the wall changes and when the model is scaled;
  the preview of Add hole shows the found depth. If no surface is found within 30 mm, the hole stays 30 mm deep and
  the panel says so.
- Project files store the mode and the offset.

## Capabilities

### New Capabilities

### Modified Capabilities
- `hollowing`: Drain holes (depth mode, offset, cut without Hollow), Cavity and holes in slices (holes on solid models).
- `project-files`: Hollowing in projects (depth mode and offset).

## Impact

- `src/core/hollow.{hpp,cpp}`: `DrainHole::through`, `offset`; `resolveHoleDepth()`; cylinders use the resolved depth.
- `src/core/bvh.{hpp,cpp}`: distance-to-surface query (for the Hollow cavity).
- `src/core/slicer.cpp`: holes cut on models without Hollow (no cavity pass); depth resolved in the workers.
- `src/project`: two keys per hole.
- `src/app/hollowcontroller.*`, `qml/HollowPanel.qml`: mode, offset, preview depth, messages.
- Tests: core (STL cavity box, Hollow cavity, tilted hole, offset, nothing found), project round trip, self-test.
