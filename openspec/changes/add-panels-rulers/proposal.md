# Proposal

## Why

The 3D view and the layer preview are squeezed between two fixed panels (240 + 340 px). On a laptop screen there is
little room left to look at a model or a layer, and the panels cannot be put away. In the layer preview there is also no
way to judge sizes: a layer shows its area, but not how wide a feature is or where it sits on the plate.

## What Changes

- **Collapsible side panels**: each side panel collapses to a narrow tab at its edge (arrow and a vertical label:
  "Scene" on the left, the mode's name on the right); a click on the tab or the panel's collapse button toggles it,
  Ctrl+[ and Ctrl+] toggle the left and right panel. The viewport takes the freed width. The state persists between
  runs. The panels stay drawn on top of the viewport content.
- **Rulers in the layer preview**: top and left rulers in mm from the plate's front-left corner (X to the right, Y up as
  on the plate), following zoom and pan, with tick steps chosen for the zoom; the cursor position is marked on both
  rulers and shown in mm in the corner.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `workspace-modes`: Common left panel (collapsible side panels).
- `slicing`: Layer preview (rulers).

## Impact

- `src/app/qml/Main.qml` (panel layout), a small `SidePanelTab.qml`, `ScenePanel.qml` and the mode panels' headers
  (collapse button).
- `src/settings` (`ui/leftCollapsed`, `ui/rightCollapsed`), `Preferences`.
- `LayerPreviewItem` (plate size in mm of the sliced result), new `qml/LayerRulers.qml`.
- Self-test, README, CLAUDE.md. No core changes.
