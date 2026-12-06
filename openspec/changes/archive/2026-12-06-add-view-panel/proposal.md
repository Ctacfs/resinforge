# Proposal

## Why

With supports on the plate the scene gets crowded: dense stems hide the model surface, the raft hides the plate, and
the model hides the tips behind it. The user needs to show, fade or hide each kind of object while placing and
checking supports. View commands (Fit, Reset view) and the SpaceMouse status live in the top bar although they belong
to the view, and the left panel is only a model list. The left panel becomes two blocks: **View** and **Plates**.
"Plates" prepares the planned multi-plate hierarchy (plate → models) without implementing it.

## What Changes

- Left panel: two collapsible blocks, **View** (top) and **Plates** (below, fills the rest).
- **View** block:
  - per category — Models, Plate (grid and build volume), Raft, Support stems (stems, joints, bases, model-to-model
    ends), Support tips — a three-state switch: visible / semi-transparent / hidden;
  - one transparency slider for all semi-transparent categories;
  - Fit and Reset view buttons (moved from the top bar; the View menu entries stay);
  - SpaceMouse status (moved from the top bar).
- **Plates** block: the model list and "Clear plate" (moved), under a single plate row "Plate 1".
- Hidden objects are not drawn and not clickable (clicks pass through them); semi-transparent ones stay clickable.
  Display only: slicing and export are unaffected. Settings persist between runs (application settings, not project).
- Support geometry is built in three parts (raft, stems, tips) so they can be shown separately.

## Capabilities

### New Capabilities
- `view-panel`: per-category visibility and transparency, view commands and SpaceMouse status in the left panel.

### Modified Capabilities
- `workspace-modes`: the common left panel has the View and Plates blocks.
- `scene`: the model list and "Clear plate" live in the Plates block under a plate row.

## Impact

- `src/core/support.*`: geometry split into raft / stems / tips meshes.
- `src/app`: viewport render items gain a category and an opacity; a blended pipeline for semi-transparent items
  (drawn after opaque ones, back to front, no depth write); picking skips hidden categories; `ViewSettings` in the
  settings store; `qml/ViewBlock.qml`, `qml/ScenePanel.qml` (Plates block), top bar cleanup.
- Not included: multiple plates, collapsible side panels (tab at the edge), per-model visibility, clipping planes.
