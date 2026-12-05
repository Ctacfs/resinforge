# transform-gizmo Specification

## Purpose
Interactive move, rotate and scale handles in the viewport for the selected model, complementing the exact fields of the Transform panel.

## Requirements
### Requirement: Gizmo modes
The Transform panel SHALL provide a toggle in the header of the Move, Rotate and Scale sections that activates the gizmo of that kind; at most one gizmo mode SHALL be active, activating one deactivates the others. The keys G, R and S SHALL toggle the move, rotate and scale gizmo, and Esc SHALL turn the active gizmo off, when no text field has keyboard focus. The gizmo SHALL be shown only in the Transform mode and only while exactly one model is selected; the active gizmo mode SHALL be kept while the selection changes.

#### Scenario: Switch gizmo
- **WHEN** the move gizmo is active and the user clicks the Rotate section's toggle
- **THEN** the rotate gizmo replaces the move gizmo and the Move toggle is off

#### Scenario: Keyboard
- **WHEN** a single model is selected and the user presses R in the viewport
- **THEN** the rotate gizmo appears on the model; pressing Esc hides it

#### Scenario: No single selection
- **WHEN** the scale gizmo is active and the user selects a second model
- **THEN** the gizmo is hidden, the Scale toggle stays on, and the gizmo reappears when a single model is selected again

### Requirement: Gizmo appearance
The gizmo SHALL be drawn at a fixed point of the selected model (the center of the model's own bounding box, carried along by the model's placement), on top of the models, at a constant size on screen. The gizmo SHALL move with the model when it is moved or scaled, and SHALL stay in place when the model is rotated. Axis handles SHALL use the axis colors of the panel (X red, Y green, Z blue). The handle under the cursor SHALL be highlighted before dragging.

#### Scenario: Constant size
- **WHEN** the user zooms in or out with a gizmo shown
- **THEN** the gizmo keeps its size on screen

#### Scenario: Hover highlight
- **WHEN** the cursor is over the X arrow of the move gizmo
- **THEN** the X arrow is highlighted

### Requirement: Move gizmo
The move gizmo SHALL offer arrows for X, Y and Z and squares for the XY, XZ and YZ planes. Dragging an arrow SHALL move the model along that plate axis so that the grabbed point follows the cursor along the axis; dragging a square SHALL move it in that plane. Dragging the model body (not a handle) with the move gizmo active SHALL move the model in the plate plane. Moving along Z SHALL change the elevation and is not available while "Keep on plate" is on.

#### Scenario: Move along X
- **WHEN** the user drags the X arrow 20 mm worth to the right
- **THEN** the model's X position increases by 20 mm and Y and Z are unchanged

#### Scenario: Z with keep on plate
- **WHEN** "Keep on plate" is on
- **THEN** the Z arrow and the XZ/YZ squares are shown dimmed and cannot be dragged

### Requirement: Rotate gizmo
The rotate gizmo SHALL offer rings around the plate X, Y and Z axes and an outer ring around the view axis. Dragging a ring SHALL rotate the model around the corresponding axis through the model center by the angle the cursor sweeps around the gizmo center. Rotation SHALL be composed with the current rotation in the same way as the panel's step buttons (about plate axes), and the rotation fields SHALL show the result. During the drag the model SHALL turn in place around the gizmo center: that point SHALL keep its X/Y position (the footprint center is not held fixed, since the bounding box changes with the angle), and the gizmo SHALL not move.

#### Scenario: Rotate around Z
- **WHEN** the user drags the Z ring a quarter turn counter-clockwise as seen from above
- **THEN** the model is rotated by +90° around Z

#### Scenario: Asymmetric model turns in place
- **WHEN** the user rotates a mug with a handle by 45° with the Z ring
- **THEN** the mug and the gizmo turn around a fixed point instead of wandering as the bounding box changes

#### Scenario: View ring
- **WHEN** the user drags the outer ring
- **THEN** the model rotates around the current view direction and the rotation fields are updated

### Requirement: Scale gizmo
The scale gizmo SHALL offer a cube handle per plate axis and a center handle. Dragging an axis cube SHALL scale along that axis by the ratio of the cursor's distance from the gizmo center along the axis to the distance at the start of the drag; dragging the center handle SHALL scale uniformly by the ratio of screen distances from the center. With "Proportional" on, every handle SHALL scale uniformly. Scale limits SHALL be those of the panel.

#### Scenario: Uniform scale
- **WHEN** the user drags the center handle to twice its starting distance from the gizmo center
- **THEN** the model is scaled to 200 % on all axes

#### Scenario: One axis
- **WHEN** "Proportional" is off and the user drags the Z cube
- **THEN** only the Z scale changes

### Requirement: Drag feedback and snapping
During a drag the viewport SHALL show the current change next to the cursor (distance in mm for move, angle in degrees for rotate, percent for scale). Holding Ctrl SHALL snap the change to 1 mm steps, to the rotation step set in the panel, or to 5 % steps.

#### Scenario: Snap rotation
- **WHEN** the rotation step is 15° and the user drags a ring with Ctrl held
- **THEN** the rotation changes in multiples of 15° and the label shows the snapped angle

### Requirement: Drag undo and cancel
One gizmo drag SHALL create exactly one undo step, however long it lasts. Pressing Esc or the right mouse button during a drag SHALL cancel it: the model returns to its placement before the drag and no undo step is added.

#### Scenario: One step
- **WHEN** the user drags a model with the move gizmo for several seconds, pausing in between, and then presses Ctrl+Z
- **THEN** the model returns to where it was before the drag

#### Scenario: Cancel
- **WHEN** the user presses Esc while dragging
- **THEN** the model is back at its starting placement and Undo does not offer the drag

### Requirement: Gizmo and navigation
While a gizmo is shown, pressing on empty space or on a model without a handle SHALL navigate and select as before (except dragging the model body with the move gizmo). SpaceMouse navigation SHALL keep working during a drag, and the drag SHALL follow the cursor in the moving view.

#### Scenario: Orbit with gizmo shown
- **WHEN** the rotate gizmo is shown and the user drags on empty space
- **THEN** the view orbits and the model is not changed

### Requirement: Gizmo responsiveness
Hit testing SHALL take under 1 ms per mouse event for any model size. A drag update SHALL take under 1 ms for moving and at most 5 ms for rotating or scaling a 2 M triangle model (these recompute the exact bounds so that "Keep on plate" holds during the drag). Dragging SHALL keep the viewport's frame rate targets, and the model's vertices SHALL not be re-uploaded during a drag.

#### Scenario: Drag a large model
- **WHEN** the user drags a 2 M triangle model with the move gizmo
- **THEN** the view stays at 60 FPS and no vertex upload happens
