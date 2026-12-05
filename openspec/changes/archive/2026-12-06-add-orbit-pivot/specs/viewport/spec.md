## MODIFIED Requirements

### Requirement: Zoom does not stall
Zooming and panning SHALL never stall near the orbit center: their speed SHALL be computed from the distance to the orbit center but from no less than the configured close-range distance (Preferences → Navigation, default 15 mm). Once the camera is closer to the orbit center than that distance, further zooming in SHALL move the orbit center forward along the view direction, so the camera keeps moving at the speed it had at that distance.

#### Scenario: Holding zoom-in
- **WHEN** the user keeps pushing the SpaceMouse cap to zoom in
- **THEN** the view keeps moving forward, also after reaching the orbit center, instead of slowing down to a halt

#### Scenario: Close-range speed floor
- **WHEN** the close-range distance is 15 mm and the camera is 2 mm from the orbit center
- **THEN** a zoom or pan step moves the view as far as it would at 15 mm

## ADDED Requirements

### Requirement: Orbit center on double-click
When enabled (default), double-clicking a model with the left mouse button SHALL move the orbit center to the surface point under the cursor while keeping the camera position and direction, so the view does not move. Mouse and SpaceMouse rotation SHALL then turn around that point and zoom SHALL move towards it. Double-clicking empty space SHALL leave the orbit center unchanged. The first click of the double-click selects as a single click does. "Fit" and "Reset view" SHALL set the orbit center as before.

#### Scenario: Set the orbit center on a detail
- **WHEN** the user double-clicks the handle of a model
- **THEN** the view does not jump, and rotating afterwards turns the view around the clicked point on the handle

#### Scenario: Double-click on empty space
- **WHEN** the user double-clicks the background
- **THEN** the orbit center stays where it was

#### Scenario: Disabled
- **WHEN** "Double-click sets the orbit center" is off and the user double-clicks a model
- **THEN** only the selection changes

### Requirement: Orbit center reset on right double-click
When double-click orbit center is enabled, double-clicking with the right mouse button SHALL move the orbit center, without moving the camera, to the center of the bounding box of the selected models; with no selection, to the center of the build plate (on the plate surface).

#### Scenario: Back to the model center
- **WHEN** one model is selected and the user right-double-clicks anywhere in the viewport
- **THEN** the orbit center moves to the center of that model's bounding box and the view does not move

#### Scenario: No selection
- **WHEN** no model is selected and the user right-double-clicks
- **THEN** the orbit center moves to the center of the plate

### Requirement: Orbit center marker
When enabled (default), the viewport SHALL show a small marker at the orbit center while the view is being rotated, panned or zoomed and for about one second afterwards, and right after the orbit center was set by double-click. The marker SHALL keep a constant size on screen and be drawn on top of the models.

#### Scenario: Marker while rotating
- **WHEN** the marker is enabled and the user rotates the view
- **THEN** the marker is visible at the orbit center and disappears about one second after the motion stops

#### Scenario: Marker disabled
- **WHEN** "Show orbit center" is off
- **THEN** no marker is shown
