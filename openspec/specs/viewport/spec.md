# viewport Specification

## Purpose
Shows the printer build plate and the loaded models in 3D and lets the user navigate the scene quickly and precisely.

## Requirements
### Requirement: Scene display
The viewport SHALL display the build plate of the selected printer (initially the Anycubic Photon Mono 4K, 134.4 × 84 mm plate) and all models on the plate with their current transforms, with lighting that makes surface shape readable. Selected models SHALL be highlighted. A model that is not fully inside the build volume SHALL be tinted red (also when selected, in a lighter shade). Picking (zoom to the point under the cursor, click selection) SHALL use the transformed models. "Fit to view" SHALL frame the selected models, or all models when none is selected.

#### Scenario: Empty scene
- **WHEN** the application starts without a model
- **THEN** the build plate is shown, viewed from a default angle, with a hint on how to open a model

#### Scenario: Model loaded
- **WHEN** a model has been loaded onto an empty plate
- **THEN** it is shown centered on the build plate, resting on it, and the camera frames it

#### Scenario: Further models keep the camera
- **WHEN** a model is added while other models are on the plate
- **THEN** the camera does not move

#### Scenario: Transformed model
- **WHEN** a model has been moved, rotated or scaled
- **THEN** the viewport shows it in its new placement, and zooming with the cursor over the model zooms towards the point under the cursor on the transformed surface

#### Scenario: Selection highlight
- **WHEN** a model is selected
- **THEN** it is drawn in the highlight color while unselected models keep the normal color

### Requirement: Mouse navigation
The viewport SHALL support orbit, pan, wheel zoom and a "fit to view" action. By default the left button orbits, the middle and right buttons pan, and the wheel zooms towards the point under the cursor. The following SHALL be configurable in the Preferences window:
- orbit button: left (default) or middle; the other of the two, and the right button, pan;
- wheel zoom direction (normal / inverted);
- zoom to cursor on (default) or off; when off the wheel zooms towards the center of the view;
- orbit speed.

#### Scenario: Zoom to cursor
- **WHEN** zoom to cursor is enabled and the user scrolls the wheel with the cursor over a point of the model
- **THEN** the camera zooms so that this point stays under the cursor

#### Scenario: Zoom to center
- **WHEN** zoom to cursor is disabled and the user scrolls the wheel anywhere in the viewport
- **THEN** the camera zooms towards the center of the view

#### Scenario: Middle button orbits
- **WHEN** the orbit button is set to middle and the user drags with the middle button
- **THEN** the view orbits, and dragging with the left button pans

#### Scenario: Inverted wheel
- **WHEN** wheel zoom is inverted and the user scrolls up
- **THEN** the camera zooms out

#### Scenario: Fit to view
- **WHEN** the user triggers "fit to view"
- **THEN** the camera frames the model (or the plate if no model is loaded)

### Requirement: Rendering performance
On the reference machine the viewport SHALL render a 2,000,000-triangle model at the display refresh rate (at least 60 FPS) during continuous navigation, and SHALL NOT redraw when nothing changes.

#### Scenario: Navigating a heavy model
- **WHEN** a 2,000,000-triangle model is orbited continuously on the reference machine
- **THEN** the performance overlay reports at least 60 FPS with no visible stutter

#### Scenario: Idle
- **WHEN** the user does not interact and nothing in the scene changes
- **THEN** no new frames are rendered

### Requirement: Performance overlay
The viewport SHALL provide a toggleable overlay showing frame time, FPS, triangle count and the last model load time; it SHALL be hidden by default.

#### Scenario: Toggle overlay
- **WHEN** the user presses the overlay shortcut (F12)
- **THEN** the overlay appears, and pressing it again hides it

### Requirement: Native Wayland
On Linux Wayland sessions the application SHALL run as a native Wayland client without requiring XWayland.

#### Scenario: KDE Plasma Wayland
- **WHEN** the application is started in a KDE Plasma Wayland session
- **THEN** it runs on the Wayland platform plugin and all viewport features work

### Requirement: Zoom does not stall
Zooming and panning SHALL never stall near the orbit center: their speed SHALL be computed from the distance to the orbit center but from no less than the configured close-range distance (Preferences → Navigation, default 15 mm). Once the camera is closer to the orbit center than that distance, further zooming in SHALL move the orbit center forward along the view direction, so the camera keeps moving at the speed it had at that distance.

#### Scenario: Holding zoom-in
- **WHEN** the user keeps pushing the SpaceMouse cap to zoom in
- **THEN** the view keeps moving forward, also after reaching the orbit center, instead of slowing down to a halt

#### Scenario: Close-range speed floor
- **WHEN** the close-range distance is 15 mm and the camera is 2 mm from the orbit center
- **THEN** a zoom or pan step moves the view as far as it would at 15 mm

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
