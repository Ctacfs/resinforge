## MODIFIED Requirements

### Requirement: Preferences window
The system SHALL provide a Preferences window, opened from the menu and with the platform's standard shortcut (`Ctrl+,`; `Cmd+,` on macOS), that lists settings sections on the left and shows the selected section on the right. The sections SHALL be "Navigation", "SpaceMouse", "Mouse" and "Models".

#### Scenario: Open preferences
- **WHEN** the user presses `Ctrl+,` (or chooses *Edit → Preferences…*)
- **THEN** the Preferences window opens with the section list and the first section selected

#### Scenario: Window is non-blocking
- **WHEN** the Preferences window is open
- **THEN** the main window remains usable, including viewport navigation

## ADDED Requirements

### Requirement: Navigation settings
The "Navigation" section SHALL hold settings shared by mouse and SpaceMouse navigation:
- "Double-click sets the orbit center" (on by default; covers both the left double-click on the surface and the right double-click reset);
- "Show orbit center" (on by default);
- close-range distance for zoom and pan speed, 1–100 mm (default 15 mm).

Changes SHALL apply immediately and follow the window's OK / Apply / Cancel behavior and "Restore defaults" like the other sections.

#### Scenario: Turn off the marker
- **WHEN** the user unchecks "Show orbit center" and rotates the view
- **THEN** no marker appears, and after OK the setting is kept across restarts

#### Scenario: Out-of-range distance in the file
- **WHEN** the settings file contains a close-range distance of 500
- **THEN** the application uses 100 mm
