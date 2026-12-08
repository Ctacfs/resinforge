# Design

## Context

`Main.qml` lays out a fixed-width `ScenePanel` (240 px), the viewport area and a `StackLayout` of mode panels (340 px)
in a `RowLayout`. The layer preview (`LayerPreviewItem`) fills the viewport area in the Slice mode and exposes
`imageRect` (the layer image in item coordinates) and `zoom`.

**Goals:** put either panel away with one click or key and get the space for the view; read sizes and positions on a
layer in mm.

**Non-goals:** floating or detachable panels, resizable panel widths, rulers in the 3D view, time to a layer and
moving the layer slider to the viewport (next changes).

## Decisions

### D0. Sides
The mode panel goes to the left, below the mode buttons that switch it; the common panel (View, Plates) to the right.
The view cube and the layer range slider anchor to the viewport's right edge (cube top right, slider below it, handle
labels on the slider's left), next to the common panel whose View block they belong with. Only the order in the
`RowLayout` and the anchors change; the panels' content stays as is.

### D1. Collapse in the layout, not as an overlay
A collapsed panel is replaced in the `RowLayout` by a 22 px tab, so the viewport area grows: the view cube, the layer
range slider and the layer preview keep their places relative to the visible area and never end up under a panel.
The width change is animated (150 ms); the viewport only resizes (no item rebuild, no vertex upload). Panels stay above
the viewport content in z order, as now.

### D2. Controls
Each panel gets a small ‹ / › button in its top inner corner; the collapsed tab shows the opposite arrow and the
panel's name rotated (left: the active mode's name, right: "Scene"). Ctrl+[ and Ctrl+] toggle the left and right panel
(not used elsewhere; Tab keeps moving focus between fields). Collapsing the mode panel does not change the mode, and
switching modes keeps it collapsed. Keyboard shortcuts of a collapsed panel's mode (H, E, X, ...) keep working.

### D3. Persistence
`ui/leftCollapsed` and `ui/rightCollapsed` in the settings file via `SettingsStore`, exposed by `Preferences` and saved
immediately, like the View block's collapse state.

### D4. Rulers
`LayerPreviewItem` exposes the plate size in mm of the shown result (`plateWidthMm`, `plateDepthMm`: resolution ×
pixel size of the printer the layers were sliced for), so the scale is `imageRect.width / plateWidthMm` px per mm.
Origin: the plate's front-left corner, X to the right, Y up (the image's bottom-left corner as shown). A QML `Canvas`
pair (top 20 px, left 28 px) overlays the preview and repaints on `viewChanged` and cursor moves; ticks use the
smallest step of 0.1/0.5/1/5/10/50/100 mm that keeps labels at least 50 px apart (minor ticks at a fifth of it). The
cursor's position is a line on each ruler and "X … Y … mm" in the corner where the rulers meet. Painting is a few
hundred lines; the layer image itself is not redrawn for ruler updates.

## Risks / Trade-offs

- If the image is mirrored for a printer (none of the current formats), the axis direction would have to follow it;
  the plate-corner origin is taken from the shown image, so a later mirror option must update D4.
- Collapsing animates the viewport size, which re-renders a few frames; at our frame times this is not noticeable.
