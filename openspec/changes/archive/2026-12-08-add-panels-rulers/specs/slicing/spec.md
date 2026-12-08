## MODIFIED Requirements

### Requirement: Layer preview
After slicing, the Slice panel SHALL offer a layer slider (also stepped with the arrow keys and the mouse wheel) and a 2D view of the selected layer's image replacing the 3D view while active, with zoom towards the cursor, panning, nearest-neighbour pixels at high zoom, the plate outline, the layer number, its height and its lit area, and rulers along the top and left edges in mm from the plate's front-left corner (X to the right, Y up as on the plate) that follow zoom and pan with readable tick steps and mark the cursor position, whose X and Y in mm are shown where the rulers meet. The user SHALL be able to switch back to the 3D view at any time.

#### Scenario: Browse layers
- **WHEN** the user drags the layer slider
- **THEN** the 2D view shows the image of each selected layer without visible delay

#### Scenario: Measure on a layer
- **WHEN** the user points at a feature of a layer in the preview, zoomed in
- **THEN** the rulers show finer ticks, mark the cursor on both edges, and the corner shows its X and Y in mm from the
  plate's front-left corner
