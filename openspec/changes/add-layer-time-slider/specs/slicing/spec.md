## MODIFIED Requirements

### Requirement: Layer preview
After slicing, the Slice mode SHALL offer a 2D view of the selected layer's image replacing the 3D view while active, with a vertical layer slider on the viewport's right edge in the place of the 3D view's layer range slider (one handle over the sliced layers; dragged, stepped with the wheel over it, and with the arrow keys and PgUp/PgDn), whose label and the view's info line show the time at which the layer is finished ("after … of …", from the print time model), with zoom towards the cursor, panning, nearest-neighbour pixels at high zoom, the plate outline, the layer number, its height and its lit area, and rulers along the top and left edges in mm from the plate's front-left corner (X to the right, Y up as on the plate) that follow zoom and pan with readable tick steps and mark the cursor position, whose X and Y in mm are shown where the rulers meet. The user SHALL be able to switch back to the 3D view at any time.

#### Scenario: Browse layers
- **WHEN** the user drags the layer slider on the viewport's right edge
- **THEN** the 2D view shows the image of each selected layer without visible delay

#### Scenario: Measure on a layer
- **WHEN** the user points at a feature of a layer in the preview, zoomed in
- **THEN** the rulers show finer ticks, mark the cursor on both edges, and the corner shows its X and Y in mm from the
  plate's front-left corner

#### Scenario: Time to a layer
- **WHEN** the preview shows layer 10 of 100 with 6 bottom layers (35 s, lift 8 mm at 1 mm/s), normal 2.5 s with 6 mm
  at 2 mm/s, retract 3 mm/s, light-off 1.0 / 0.5 s, no transition layers
- **THEN** the label shows the time after 6 × (35 + 1 + 8 + 8/3) + 4 × (2.5 + 0.5 + 3 + 2) seconds, of the total print
  time

### Requirement: Print statistics
After slicing, the panel SHALL show the number of layers, the total height, the resin volume (sum over layers of the lit pixel coverage × pixel area × layer height, in ml), the largest layer area and the estimated print time. The time estimate SHALL sum, per layer, the exposure (bottom, transition stepping linearly from bottom to normal, normal), the light-off delay, and the lift and retract movement times (lift height at lift speed, the same distance back at the retract speed). The same per-layer times summed up to a layer SHALL give the time at which that layer is finished; the print time is that of the last layer.

#### Scenario: Print time
- **WHEN** 100 layers are sliced with 6 bottom layers (35 s, lift 8 mm at 1 mm/s), normal 2.5 s with 6 mm at 2 mm/s, retract 3 mm/s, light-off 1.0 / 0.5 s, no transition layers
- **THEN** the estimate equals 6 × (35 + 1 + 8 + 8/3) + 94 × (2.5 + 0.5 + 3 + 2) seconds
