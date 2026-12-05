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
Mode panels SHALL stay visible when no model is loaded, with their controls disabled. When models are on the plate but there is not exactly one selected model, the panel SHALL show a hint ("Select a model" with none selected, "Select a single model" with several selected) and disable the controls that act on a single model; controls that act on the whole plate stay enabled.

#### Scenario: Empty scene
- **WHEN** no model is loaded
- **THEN** the Transform panel is shown with all inputs and buttons disabled

#### Scenario: Nothing selected
- **WHEN** models are on the plate and none is selected
- **THEN** the Transform panel shows "Select a model"

#### Scenario: Several selected
- **WHEN** two models are selected
- **THEN** the Transform panel shows "Select a single model"

### Requirement: Common left panel
The main window SHALL show a left panel whose content is the same in every mode (initially the model list), next to the viewport, while the right panel shows the active mode's controls.

#### Scenario: Switching modes keeps the left panel
- **WHEN** the user switches from one mode to another
- **THEN** the left panel and its content stay unchanged and only the right panel changes
