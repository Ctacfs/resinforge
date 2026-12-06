## MODIFIED Requirements

### Requirement: Mode bar
The main window SHALL show a mode bar with the modes "Transform", "Supports" and "Slice", exactly one of which is active. Switching the mode SHALL change the side panel and the viewport tools to those of the selected mode without reloading the model or changing the camera. Ctrl+1, Ctrl+2 and Ctrl+3 (Cmd on macOS) SHALL switch to
Transform, Supports and Slice, and each mode button's tooltip SHALL name its shortcut.

#### Scenario: Default mode
- **WHEN** the application starts
- **THEN** the "Transform" mode is active and the Transform panel is shown

#### Scenario: Unavailable modes
- **WHEN** a mode is not implemented yet (none in this version)
- **THEN** its button is visible but disabled, and its tooltip says that the mode is not available yet

#### Scenario: Supports mode
- **WHEN** the user clicks "Supports"
- **THEN** the Supports panel with the Place/Edit/Free edit tools, the support profile and the raft settings is shown

#### Scenario: Slice mode
- **WHEN** the user clicks "Slice"
- **THEN** the Slice panel with the resin profile is shown, also when no model is on the plate

#### Scenario: Mode shortcuts
- **WHEN** the user presses Ctrl+2, also while a number field has focus
- **THEN** the Supports mode becomes active; hovering the "Supports" button shows "Supports (Ctrl+2)"
