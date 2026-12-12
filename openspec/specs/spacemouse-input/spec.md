# spacemouse-input Specification

## Purpose
Lets users navigate the 3D scene with a 3Dconnexion SpaceMouse, which is the most comfortable way to inspect models while working with the regular mouse.

## Requirements
### Requirement: SpaceMouse navigation
When a SpaceMouse is available, the system SHALL map its axes to camera motion: sliding the cap pans, pushing/pulling it zooms, tilting it forward/backward and twisting it rotates the view around the model, with motion speed proportional to deflection. The mapping SHALL be configurable in the Preferences window:
- navigation mode: "object" (the scene follows the cap; default) or "camera" (the cap moves the camera, so every axis acts in the opposite direction);
- roll: when enabled, sideways tilt banks the view and all rotation is free around the view's own axes (no horizon lock, the view can turn upside down and back); disabled by default so that the horizon stays level and tilting stops at the top and bottom views;
- inversion of each of the six axes individually, applied on top of the mode;
- overall sensitivity, plus separate translation (pan and zoom) and rotation speed;
- dead zone: deflection below this threshold is ignored.

Defaults SHALL reproduce the previous fixed behavior.

#### Scenario: Horizon stays level
- **WHEN** roll is disabled (default) and the user tilts the cap sideways
- **THEN** the view does not bank (roll)

#### Scenario: Roll enabled
- **WHEN** roll is enabled and the user tilts the cap sideways
- **THEN** the view banks around the viewing direction

#### Scenario: Rotate with the cap
- **WHEN** the user twists or tilts the SpaceMouse cap while the window is focused
- **THEN** the view rotates smoothly around the model for as long as the cap is deflected

#### Scenario: Camera mode
- **WHEN** the mode is "camera" and the user slides the cap to the right
- **THEN** the view pans in the opposite direction to object mode (the camera moves right, so the scene moves left)

#### Scenario: Invert one axis
- **WHEN** only "invert zoom" is enabled
- **THEN** pushing/pulling zooms in the opposite direction while all other axes are unchanged

#### Scenario: Dead zone
- **WHEN** the dead zone is raised and the cap is deflected slightly less than the threshold
- **THEN** the view does not move

#### Scenario: Simultaneous use with the mouse
- **WHEN** the user navigates with the SpaceMouse while moving the regular mouse
- **THEN** both inputs work without blocking each other

### Requirement: Device buttons
The system SHALL map the SpaceMouse's two main buttons to "fit to view" and "reset view" by default.

#### Scenario: Fit button
- **WHEN** the user presses the first SpaceMouse button
- **THEN** the camera fits the model to the view

### Requirement: Smooth motion
SpaceMouse motion SHALL be applied every rendered frame with a small dead zone so that the view moves smoothly and does not drift when the cap is released.

#### Scenario: Release the cap
- **WHEN** the user releases the cap
- **THEN** the view stops moving and does not drift

### Requirement: Graceful absence
The application SHALL start and work normally when no SpaceMouse, driver or daemon is present, and SHALL pick up the device if the daemon becomes available later.

#### Scenario: No daemon
- **WHEN** the application starts and spacenavd is not running
- **THEN** the application works with mouse navigation and shows no error dialog

#### Scenario: Daemon started later
- **WHEN** spacenavd is started while the application is running
- **THEN** SpaceMouse navigation becomes available within a few seconds without restarting the application

### Requirement: Focus handling
SpaceMouse input SHALL only affect the ResinTinker window while it is focused.

#### Scenario: Window not focused
- **WHEN** another application has focus and the user moves the SpaceMouse
- **THEN** the ResinTinker view does not move

### Requirement: Live input indicator
The SpaceMouse section of the Preferences window SHALL show the current raw deflection of all six axes and mark the dead-zone band, as a permanent feature for tuning and testing devices.

#### Scenario: Indicator follows the cap
- **WHEN** the Preferences window is focused and the user deflects the cap
- **THEN** the bar for each deflected axis moves accordingly, highlighted once it leaves the dead zone

#### Scenario: Dead zone shown
- **WHEN** the user changes the dead zone
- **THEN** the marked band on every axis changes width accordingly
