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
The viewport SHALL provide a toggleable overlay showing frame time, FPS, triangle count, the last model load time, the last slice (time and layers), the app's resident memory, its CPU time and CPU load, and the GPU time of a frame with the GPU load when the graphics API reports it ("—" otherwise); it SHALL be hidden by default, and the process numbers SHALL be sampled only while it is shown.

#### Scenario: Toggle overlay
- **WHEN** the user presses the overlay shortcut (F12)
- **THEN** the overlay appears, and pressing it again hides it

#### Scenario: Process numbers
- **WHEN** the overlay is shown after slicing a model
- **THEN** it shows the slice time and layer count, the app's memory in MB and its CPU load, updated every second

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

### Requirement: Layer range slider
The viewport SHALL show a vertical slider with two handles (bottom and top) on its right edge, left of the common panel, below the view cube,
in every mode while the plate has models. Its scale SHALL be layers of the Slice resin's layer height, from 0 to the top
of the highest object (models and supports); labels next to the handles SHALL show the layer number and its height in
mm. Everything above the top handle and below the bottom handle SHALL be cut away in the view (models, supports,
drain holes and previews; not the plate, its grid and outline, or the raft), and the faces cut open SHALL be filled
with a solid cap color (semi-transparent models: a semi-transparent cap). The wheel over the slider SHALL move the nearer handle by one layer; double-click on a handle
SHALL move it back to its end. A layer height change SHALL keep the handles at the same height. Clicks, hover previews,
double-click orbit centers and zoom to cursor SHALL pass through the cut-away parts. The slider SHALL affect only the
view: slicing, export, the build volume check and project files SHALL NOT change, and the handles SHALL start at the
ends when a file is opened. Navigation with the clip active SHALL keep the rendering performance requirement.

#### Scenario: Cut the top off
- **WHEN** the user drags the top handle of a hollowed sphere down to its middle layer
- **THEN** the upper half disappears, the cut ring is drawn in the cap color, and the label shows that layer's number
  and height

#### Scenario: Supports through the cut
- **WHEN** the top handle hides the upper half of a model and the user clicks in the Supports mode where the hidden
  part was
- **THEN** the support goes on the visible surface behind the click, not on the hidden part

#### Scenario: View only
- **WHEN** the clip is active and the user slices and exports
- **THEN** the layers are complete and the slice result is not outdated by moving the handles

#### Scenario: Layer preview
- **WHEN** the layer preview is shown in the Slice mode
- **THEN** the slider in the same place has a single handle over the sliced layers for the previewed layer, and the
  3D view's range comes back unchanged when the 3D view is shown again

### Requirement: Section under the cursor
While the Section under the cursor switch is on, in every mode, while the cursor is over a model and no drag (gizmo,
hole, support, handle or navigation) is in progress, the viewport SHALL draw
the outline of the section of all models at the height of the point under the cursor (sampled at the middle of that
layer, as the slicer does), on top of the models, with a label next to the cursor: the section area in mm², the layer
number and its height. The outline SHALL be recomputed in the background when the cursor moves to another layer,
without blocking the interface, and SHALL show within 50 ms for a 2,000,000-triangle model on the reference machine.
A switch in the View block SHALL turn it off.

#### Scenario: Area of a cylinder section
- **WHEN** the cursor is over the side of a vertical cylinder of 10 mm radius in the Supports mode
- **THEN** a circle outline is drawn at that height and the label shows about 314 mm² (within 1 %)

#### Scenario: Hollow section
- **WHEN** the cursor is over a model whose mesh has an inner cavity
- **THEN** both the outer and the inner outline are drawn and the area is the outer minus the inner area

### Requirement: View cube
The viewport SHALL show a view cube at its top right, left of the common panel, that turns with the camera. Its faces
SHALL be labeled Top, Bottom, Front, Back, Left and Right, with the X, Y and Z axes in red, green and blue. A click on a
face SHALL turn the camera to look at that side, a click on an edge or a corner to the view between the adjoining
faces; the turn SHALL be animated (about 0.3 s) around the current orbit center, keeping the distance. Top SHALL look
straight down with +Y up on the screen.

#### Scenario: Snap to the front
- **WHEN** the user clicks the Front face of the cube
- **THEN** the camera turns to look along +Y at the orbit center, and the cube shows Front facing the user

#### Scenario: Corner view
- **WHEN** the user clicks the corner between Top, Front and Right
- **THEN** the camera looks from that corner toward the orbit center
