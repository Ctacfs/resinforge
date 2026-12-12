## MODIFIED Requirements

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
