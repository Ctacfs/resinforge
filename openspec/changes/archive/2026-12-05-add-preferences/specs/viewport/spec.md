# Spec Delta

## MODIFIED Requirements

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
