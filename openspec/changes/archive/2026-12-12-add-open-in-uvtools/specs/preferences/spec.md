## MODIFIED Requirements

### Requirement: Preferences window
The system SHALL provide a Preferences window, opened from the menu and with the platform's standard shortcut (`Ctrl+,`; `Cmd+,` on macOS), that lists settings sections on the left and shows the selected section on the right. The sections SHALL be "Navigation", "SpaceMouse", "Mouse", "Models", "Units" (length unit: millimeters or inches; speed unit: mm/s or mm/min; both stored and applied like the other settings) and "External tools" (the UVtools path, empty for automatic, with Browse…, what was found and a Test button that starts UVtools).

#### Scenario: Open preferences
- **WHEN** the user presses `Ctrl+,` (or chooses *Edit → Preferences…*)
- **THEN** the Preferences window opens with the section list and the first section selected

#### Scenario: Window is non-blocking
- **WHEN** the Preferences window is open
- **THEN** the main window remains usable, including viewport navigation

#### Scenario: External tools
- **WHEN** the user opens the "External tools" section with no path set and UVtools installed at `/usr/bin/uvtools`
- **THEN** the section shows "Found: /usr/bin/uvtools"; Test starts UVtools
