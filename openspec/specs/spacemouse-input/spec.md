# spacemouse-input Specification

## Purpose
Lets users navigate the 3D scene with a 3Dconnexion SpaceMouse, which is the most comfortable way to inspect models while working with the regular mouse.

## Requirements
### Requirement: SpaceMouse navigation
When a SpaceMouse is available, the system SHALL map its axes to camera motion: sliding the cap pans, pushing/pulling it zooms, tilting it forward/backward and twisting it rotates the view around the model, with motion speed proportional to deflection. Sideways tilt (roll) SHALL be ignored so that the horizon stays level. In the default "object" mapping the scene follows the cap.

#### Scenario: Horizon stays level
- **WHEN** the user tilts the cap sideways
- **THEN** the view does not bank (roll)

#### Scenario: Rotate with the cap
- **WHEN** the user twists or tilts the SpaceMouse cap while the window is focused
- **THEN** the view rotates smoothly around the model for as long as the cap is deflected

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
SpaceMouse input SHALL only affect the ResinForge window while it is focused.

#### Scenario: Window not focused
- **WHEN** another application has focus and the user moves the SpaceMouse
- **THEN** the ResinForge view does not move
