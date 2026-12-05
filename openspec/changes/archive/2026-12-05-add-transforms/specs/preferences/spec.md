## MODIFIED Requirements

### Requirement: Preferences window
The system SHALL provide a Preferences window, opened from the menu and with the platform's standard shortcut (`Ctrl+,`; `Cmd+,` on macOS), that lists settings sections on the left and shows the selected section on the right. The sections SHALL be "SpaceMouse", "Mouse" and "Import".

#### Scenario: Open preferences
- **WHEN** the user presses `Ctrl+,` (or chooses *Edit → Preferences…*)
- **THEN** the Preferences window opens with the section list and the first section selected

#### Scenario: Window is non-blocking
- **WHEN** the Preferences window is open
- **THEN** the main window remains usable, including viewport navigation

## ADDED Requirements

### Requirement: Default model unit
The "Import" section SHALL let the user choose the default unit for models whose files carry no unit: millimeters (default), centimeters or inches. The setting SHALL apply to models loaded afterwards and SHALL NOT change an already loaded model.

#### Scenario: Change default unit
- **WHEN** the user sets the default unit to "inch", applies the preferences and opens an STL file
- **THEN** the new model is interpreted in inches and the Transform panel shows "inch" as its unit

#### Scenario: Loaded model unaffected
- **WHEN** a model is loaded and the user changes the default unit
- **THEN** the loaded model keeps its size and unit
