# viewport Specification

## Purpose
Shows the printer build plate and the loaded models in 3D and lets the user navigate the scene quickly and precisely.

## Requirements
### Requirement: Scene display
The viewport SHALL display the build plate of the selected printer (initially the Anycubic Photon Mono 4K, 134.4 × 84 mm plate) and the loaded model with lighting that makes surface shape readable.

#### Scenario: Empty scene
- **WHEN** the application starts without a model
- **THEN** the build plate is shown, viewed from a default angle, with a hint on how to open a model

#### Scenario: Model loaded
- **WHEN** a model has been loaded
- **THEN** it is shown on top of the build plate and the camera frames it

### Requirement: Mouse navigation
The viewport SHALL support orbit (left drag), pan (middle drag), zoom (wheel) towards the point under the cursor, and a "fit to view" action.

#### Scenario: Zoom to cursor
- **WHEN** the user scrolls the wheel with the cursor over a point of the model
- **THEN** the camera zooms so that this point stays under the cursor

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
