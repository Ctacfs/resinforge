# Proposal

## Why

Supports are the last piece needed for a first real print. The user places supports fully by hand, prints
mostly artistic models (miniatures) and always uses a raft. Besides the usual supports grown from the plate
(and model-to-model ones when the way down is blocked), they want a support type no slicer offers: a manual
**bridge between two picked points of the model**.

## What Changes

- Supports mode becomes available, with two tools like ChituBox: **Place** and **Edit** (Tab switches;
  Ctrl+click selects while placing).
- Support types: **column** (tip on the model, straight down to the raft), **model-to-model** (automatic when
  the way down hits the model: ends on the model with a small tip), **bridge** (two picked points on the model
  joined by a stem; each end has a tip).
- "Model only" toggle: clicks pass through existing supports to the model surface (adding supports among many).
- Raft under the supports of each model (outline of the support bases plus a margin, thickness, chamfer) and the
  model lift; plate-wide settings saved with the project.
- Support profiles (tip contact diameter, penetration, tip length, stem diameter, base diameter/height):
  built-in Light/Medium/Heavy for miniatures, user profiles, on-the-fly edits, **export/import as JSON files**.
- Supports follow the model: moving and rotating about Z keep them valid; other rotations and scaling keep the
  tips on the same surface points, rebuild the stems and mark the model "changed after supports were placed"
  (shown in the model list and stored in the project).
- Supports are part of the scene history (undo/redo), are sliced and exported together with the models, and
  are saved in project files.
- New building block: a BVH for ray casts against meshes (placement, normals, blocked paths).

## Capabilities

### New Capabilities

- `supports`: support types, Place/Edit tools, selection, model-only placement, geometry, raft and lift,
  profiles with import/export, behaviour on transforms, history, slicing/export, performance.

### Modified Capabilities

- `workspace-modes`: the Supports mode is available.
- `project-files`: projects store supports, the raft/lift settings and the "changed after supports" mark.

## Impact

- Core: `bvh.hpp` (ray casts), `support.hpp` (support data, profile, geometry generation, raft), scene objects
  carry their supports; slicer input gains the generated support meshes.
- Settings: `SupportProfileStore` (JSON, like printers/resins). Project format: new keys (backward compatible).
- App: `SupportController` (QML `Supports`), `SupportPanel.qml`, viewport tools for Place/Edit, support
  rendering (one generated mesh per model, rebuilt on change).
- Follow-ups (separate changes): `add-support-editing` (drag tips, apply profile to selection, overhang
  highlight, island markers), `add-tree-supports`.
