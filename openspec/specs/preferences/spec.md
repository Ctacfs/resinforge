# preferences Specification

## Purpose

Lets users adjust how ResinTinker behaves (starting with navigation) in one place, with changes that apply immediately and persist across sessions.

## Requirements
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

### Requirement: Live preview with OK, Apply and Cancel
Changes made in the Preferences window SHALL take effect in the application immediately as a preview. The window SHALL offer OK, Apply and Cancel: Apply saves the current values and keeps the window open, OK saves and closes, Cancel closes and reverts every unsaved change to the last saved values. Closing the window in any other way (Esc, the window's close button) SHALL behave like Cancel. Apply SHALL be enabled only while there are unsaved changes.

#### Scenario: Change takes effect while navigating
- **WHEN** the user switches the SpaceMouse mode from object to camera while the Preferences window is open
- **THEN** subsequent SpaceMouse motion in the main window follows the new mode

#### Scenario: Cancel reverts
- **WHEN** the user changes a setting and clicks Cancel
- **THEN** the application uses the previous value again and the settings file is unchanged

#### Scenario: Apply saves and keeps the window open
- **WHEN** the user changes a setting and clicks Apply
- **THEN** the change is saved, the window stays open and Apply becomes disabled

#### Scenario: Close without saving
- **WHEN** the user changes a setting and closes the window with Esc
- **THEN** the change is reverted as with Cancel

### Requirement: Restore defaults
Each section SHALL offer "Restore defaults", resetting only that section's settings to their default values (as an unsaved change, like any other edit).

#### Scenario: Reset one section
- **WHEN** the user changed settings in both sections and clicks "Restore defaults" in the SpaceMouse section
- **THEN** the SpaceMouse settings return to defaults and the Mouse settings stay as they were

### Requirement: Persistence
Settings saved with OK or Apply SHALL be restored on the next start, stored in the platform's standard per-user location.

#### Scenario: Survives restart
- **WHEN** the user changes a setting, clicks OK, quits and restarts ResinTinker
- **THEN** the setting has the changed value

### Requirement: Robust stored settings
Invalid stored values (unparseable, unknown option names, out of range) SHALL be replaced by defaults or clamped to the valid range without error dialogs, and keys the application does not know SHALL be preserved when saving.

#### Scenario: Corrupt value
- **WHEN** the settings file contains a non-numeric SpaceMouse sensitivity
- **THEN** ResinTinker starts normally and uses the default sensitivity

#### Scenario: Out-of-range value
- **WHEN** the settings file contains a dead zone above the allowed maximum
- **THEN** the dead zone is clamped to the maximum

#### Scenario: Settings from a newer version
- **WHEN** the settings file contains keys unknown to this version and the user changes and applies a setting
- **THEN** the unknown keys are still present in the file afterwards

### Requirement: Alternate settings file
The application SHALL accept `--config <file>` to read and write settings from the given file instead of the default location.

#### Scenario: Isolated settings
- **WHEN** ResinTinker is started with `--config /tmp/test.conf` and a setting is changed and applied
- **THEN** the change is written to `/tmp/test.conf` and the default settings file is not modified

### Requirement: Offline settings
The preferences feature SHALL NOT perform any network access.

#### Scenario: No network
- **WHEN** settings are loaded, changed and saved
- **THEN** no network connections are made

### Requirement: Default model unit
The "Models" section SHALL let the user choose the default unit for models whose files carry no unit: millimeters (default), centimeters or inches. The setting SHALL apply to models loaded afterwards and SHALL NOT change models already on the plate.

#### Scenario: Change default unit
- **WHEN** the user sets the default unit to "inch", applies the preferences and opens an STL file
- **THEN** the new model is interpreted in inches and the Transform panel shows "inch" as its unit

#### Scenario: Loaded model unaffected
- **WHEN** a model is loaded and the user changes the default unit
- **THEN** the loaded model keeps its size and unit

### Requirement: Model spacing
The "Models" section SHALL let the user set the spacing used by Arrange and by the placement of added models, from 0 to 50 mm, default 5 mm. The same value is also editable next to "Arrange" in the Transform panel, where a change is saved at once.

#### Scenario: Wider spacing
- **WHEN** the user sets the spacing to 10 mm and presses "Arrange"
- **THEN** neighboring model footprints are at least 10 mm apart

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

### Requirement: Project settings
The Preferences window SHALL have a "Project" section with the crash-recovery autosave interval (1 to 30 minutes, default 2) and a switch to disable it.

#### Scenario: Disabled autosave
- **WHEN** the user disables autosave
- **THEN** no recovery copies are written and no restore is offered after a crash

### Requirement: Settings and profiles from ResinForge
On a start without stored ResinTinker settings, the application SHALL copy the settings of a ResinForge installation
(the same keys), and when its data folder has no profiles yet, SHALL copy ResinForge's user printer, resin and support
profiles and its crash-recovery copy. The ResinForge files SHALL be left unchanged. Nothing SHALL be copied when
`--config` or `--profiles-dir` is given. The copy SHALL happen once: later starts use the ResinTinker settings only.

#### Scenario: First start after the rename
- **WHEN** a user who used ResinForge 0.1.0-alpha.5 (with a user printer profile, an edited resin and Supports
  navigation settings) starts ResinTinker for the first time
- **THEN** the same printer and resin are selected, the user profiles are listed, the navigation settings are the
  same, and ResinForge's settings and profile files are unchanged

#### Scenario: Only once
- **WHEN** the user changes a setting in ResinTinker and starts it again
- **THEN** the changed value is kept; ResinForge's settings are not copied again

#### Scenario: Isolated runs
- **WHEN** ResinTinker is started with `--config` and `--profiles-dir`
- **THEN** nothing is read from ResinForge's settings or profiles
