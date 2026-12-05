## MODIFIED Requirements

### Requirement: Preferences window
The system SHALL provide a Preferences window, opened from the menu and with the platform's standard shortcut (`Ctrl+,`; `Cmd+,` on macOS), that lists settings sections on the left and shows the selected section on the right. The sections SHALL be "SpaceMouse", "Mouse" and "Models".

#### Scenario: Open preferences
- **WHEN** the user presses `Ctrl+,` (or chooses *Edit → Preferences…*)
- **THEN** the Preferences window opens with the section list and the first section selected

#### Scenario: Window is non-blocking
- **WHEN** the Preferences window is open
- **THEN** the main window remains usable, including viewport navigation

### Requirement: Default model unit
The "Models" section SHALL let the user choose the default unit for models whose files carry no unit: millimeters (default), centimeters or inches. The setting SHALL apply to models loaded afterwards and SHALL NOT change models already on the plate.

#### Scenario: Change default unit
- **WHEN** the user sets the default unit to "inch", applies the preferences and opens an STL file
- **THEN** the new model is interpreted in inches and the Transform panel shows "inch" as its unit

#### Scenario: Loaded model unaffected
- **WHEN** a model is loaded and the user changes the default unit
- **THEN** the loaded model keeps its size and unit

## ADDED Requirements

### Requirement: Model spacing
The "Models" section SHALL let the user set the spacing used by Arrange and by the placement of added models, from 0 to 50 mm, default 5 mm. The same value is also editable next to "Arrange" in the Transform panel, where a change is saved at once.

#### Scenario: Wider spacing
- **WHEN** the user sets the spacing to 10 mm and presses "Arrange"
- **THEN** neighboring model footprints are at least 10 mm apart
