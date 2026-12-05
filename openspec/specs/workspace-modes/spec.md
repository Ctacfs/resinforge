# workspace-modes Specification

## Purpose
Organizes the main window into work modes (Transform, Supports, Slice), each with its own side panel and viewport tools.

## Requirements
### Requirement: Mode bar
The main window SHALL show a mode bar with the modes "Transform", "Supports" and "Slice", exactly one of which is active. Switching the mode SHALL change the side panel and the viewport tools to those of the selected mode without reloading the model or changing the camera.

#### Scenario: Default mode
- **WHEN** the application starts
- **THEN** the "Transform" mode is active and the Transform panel is shown

#### Scenario: Unavailable modes
- **WHEN** a mode is not implemented yet ("Supports", "Slice" in this version)
- **THEN** its button is visible but disabled, and its tooltip says that the mode is not available yet

### Requirement: Panel without a model
Mode panels SHALL stay visible when no model is loaded, with their controls disabled.

#### Scenario: Empty scene
- **WHEN** no model is loaded
- **THEN** the Transform panel is shown with all inputs and buttons disabled
