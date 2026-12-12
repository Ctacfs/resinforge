# workspace-modes Specification

## Purpose
Organizes the main window into work modes (Transform, Supports, Slice), each with its own side panel and viewport tools.

## Requirements
### Requirement: Mode bar
The main window SHALL show a mode bar with a "Home" button (opening the Home screen, no keyboard shortcut) followed by the modes "Transform", "Hollow", "Supports" and "Slice", exactly one of which is active; while the Home screen is shown no mode button is highlighted, and choosing a mode leaves it. Switching the mode SHALL change the side panel and the viewport tools to those of the selected mode without reloading the model or changing the camera. Ctrl+1, Ctrl+2, Ctrl+3 and Ctrl+4 (Cmd on macOS) SHALL
switch to Transform, Hollow, Supports and Slice, and each mode button's tooltip SHALL name its shortcut.

#### Scenario: Default mode
- **WHEN** the application starts with a model file
- **THEN** the "Transform" mode is active and the Transform panel is shown

#### Scenario: Start without a file
- **WHEN** the application starts without a file
- **THEN** the Home screen is shown; clicking "Transform" shows the Transform mode

#### Scenario: Unavailable modes
- **WHEN** a mode is not implemented yet (none in this version)
- **THEN** its button is visible but disabled, and its tooltip says that the mode is not available yet

#### Scenario: Hollow mode
- **WHEN** the user clicks "Hollow"
- **THEN** the Hollow panel with the shell settings of the selected model and the drain holes is shown, and clicks on a model select it (drain holes are placed with the Add hole tool)

#### Scenario: Supports mode
- **WHEN** the user clicks "Supports"
- **THEN** the Supports panel with the Place/Edit/Free edit tools, the support profile and the raft settings is shown

#### Scenario: Slice mode
- **WHEN** the user clicks "Slice"
- **THEN** the Slice panel with the resin profile is shown, also when no model is on the plate

#### Scenario: Mode shortcuts
- **WHEN** the user presses Ctrl+3, also while a number field has focus
- **THEN** the Supports mode becomes active; hovering the "Supports" button shows "Supports (Ctrl+3)"

### Requirement: Panel without a model
Mode panels SHALL stay visible when no model is loaded. Controls that act on models SHALL be disabled when no model is loaded; settings that do not depend on models (such as the resin profile in the Slice panel) SHALL stay enabled. When models are on the plate but there is not exactly one selected model, the Transform panel SHALL show a hint ("Select a model" with none selected, "Select a single model" with several selected) and disable the controls that act on a single model; controls that act on the whole plate stay enabled.

#### Scenario: Empty scene
- **WHEN** no model is loaded
- **THEN** the Transform panel is shown with all inputs and buttons disabled

#### Scenario: Empty scene in Slice mode
- **WHEN** no model is loaded and the Slice mode is active
- **THEN** the resin profile can be selected and edited

#### Scenario: Nothing selected
- **WHEN** models are on the plate and none is selected
- **THEN** the Transform panel shows "Select a model"

#### Scenario: Several selected
- **WHEN** two models are selected
- **THEN** the Transform panel shows "Select a single model"

### Requirement: Common right panel
The main window SHALL show the active mode's controls in a panel on the left, below the mode buttons, and a common
panel on the right whose content is the same in every mode. The common panel SHALL contain two blocks with
collapsible headers: View (display categories, view commands, SpaceMouse status) on top and Plates (the plate with its
models) below it. The panels SHALL always be drawn on top of the viewport content. The top bar SHALL keep Open, the
mode buttons and the printer selector. Each side panel SHALL collapse to a narrow tab at its edge (an arrow and the
panel's name: the active mode's name on the left, "Scene" on the right) with a button on the panel, a click on the
tab, Ctrl+[ (left) and Ctrl+] (right); the viewport SHALL take the freed width. The collapsed state of each panel SHALL
persist between runs; switching modes SHALL keep it.

#### Scenario: Switching modes keeps the common panel
- **WHEN** the user switches from one mode to another
- **THEN** the common panel on the right and its content stay unchanged and only the left panel changes

#### Scenario: Collapse a block
- **WHEN** the user collapses the View block
- **THEN** only its header stays, the Plates block takes the freed height, and the state persists between runs

#### Scenario: Collapse a side panel
- **WHEN** the user presses Ctrl+[ in the Supports mode
- **THEN** the left panel becomes a narrow tab labeled "Supports", the viewport grows by the freed width without
  reloading the models, and after a restart the left panel is still collapsed

#### Scenario: Expand from the tab
- **WHEN** the user clicks the collapsed right tab
- **THEN** the common panel is shown again with its blocks as before
