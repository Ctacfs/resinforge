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
Zooming in towards the view center (SpaceMouse push, mouse wheel with "zoom to cursor" off) SHALL never stall: once the camera is within 5 mm of its orbit center, further zooming SHALL move the orbit center forward along the view direction, so the camera keeps moving at the speed it had at that distance.

#### Scenario: Holding zoom-in
- **WHEN** the user keeps pushing the SpaceMouse cap to zoom in
- **THEN** the view keeps moving forward, also after reaching the orbit center, instead of slowing down to a halt
