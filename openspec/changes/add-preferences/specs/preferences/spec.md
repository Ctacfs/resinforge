# Spec Delta

## Purpose

Lets users adjust how ResinForge behaves (starting with navigation) in one place, with changes that apply immediately and persist across sessions.

## ADDED Requirements

### Requirement: Preferences window
The system SHALL provide a Preferences window, opened from the menu and with the platform's standard shortcut (`Ctrl+,`; `Cmd+,` on macOS), that lists settings sections on the left and shows the selected section on the right. The initial sections SHALL be "SpaceMouse" and "Mouse".

#### Scenario: Open preferences
- **WHEN** the user presses `Ctrl+,` (or chooses *Edit → Preferences…*)
- **THEN** the Preferences window opens with the section list and the first section selected

#### Scenario: Window is non-blocking
- **WHEN** the Preferences window is open
- **THEN** the main window remains usable, including viewport navigation

### Requirement: Live application
Changes made in the Preferences window SHALL take effect immediately, without an "Apply" step or restart.

#### Scenario: Change takes effect while navigating
- **WHEN** the user switches the SpaceMouse mode from object to camera while the Preferences window is open
- **THEN** subsequent SpaceMouse motion in the main window follows the new mode

### Requirement: Restore defaults
Each section SHALL offer "Restore defaults", resetting only that section's settings to their default values.

#### Scenario: Reset one section
- **WHEN** the user changed settings in both sections and clicks "Restore defaults" in the SpaceMouse section
- **THEN** the SpaceMouse settings return to defaults and the Mouse settings stay as they were

### Requirement: Persistence
Settings SHALL be saved automatically when changed and restored on the next start, stored in the platform's standard per-user location.

#### Scenario: Survives restart
- **WHEN** the user changes a setting, quits and restarts ResinForge
- **THEN** the setting has the changed value

### Requirement: Robust stored settings
Invalid stored values (unparseable, unknown option names, out of range) SHALL be replaced by defaults or clamped to the valid range without error dialogs, and keys the application does not know SHALL be preserved when saving.

#### Scenario: Corrupt value
- **WHEN** the settings file contains a non-numeric SpaceMouse sensitivity
- **THEN** ResinForge starts normally and uses the default sensitivity

#### Scenario: Out-of-range value
- **WHEN** the settings file contains a dead zone above the allowed maximum
- **THEN** the dead zone is clamped to the maximum

#### Scenario: Settings from a newer version
- **WHEN** the settings file contains keys unknown to this version and the user changes a setting
- **THEN** the unknown keys are still present in the file afterwards

### Requirement: Alternate settings file
The application SHALL accept `--config <file>` to read and write settings from the given file instead of the default location.

#### Scenario: Isolated settings
- **WHEN** ResinForge is started with `--config /tmp/test.conf` and a setting is changed
- **THEN** the change is written to `/tmp/test.conf` and the default settings file is not modified

### Requirement: Offline settings
The preferences feature SHALL NOT perform any network access.

#### Scenario: No network
- **WHEN** settings are loaded, changed and saved
- **THEN** no network connections are made
