## MODIFIED Requirements

### Requirement: Panel without a model
Mode panels SHALL stay visible when no model is loaded, with their controls disabled. When models are on the plate but the panel needs exactly one selected model, it SHALL show a hint instead of its controls ("Select a model" with none selected, "Select a single model" with several selected).

#### Scenario: Empty scene
- **WHEN** no model is loaded
- **THEN** the Transform panel is shown with all inputs and buttons disabled

#### Scenario: Nothing selected
- **WHEN** models are on the plate and none is selected
- **THEN** the Transform panel shows "Select a model"

#### Scenario: Several selected
- **WHEN** two models are selected
- **THEN** the Transform panel shows "Select a single model"

## ADDED Requirements

### Requirement: Common left panel
The main window SHALL show a left panel whose content is the same in every mode (initially the model list), next to the viewport, while the right panel shows the active mode's controls.

#### Scenario: Switching modes keeps the left panel
- **WHEN** the user switches from one mode to another
- **THEN** the left panel and its content stay unchanged and only the right panel changes
