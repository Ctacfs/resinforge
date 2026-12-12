## MODIFIED Requirements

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

## ADDED Requirements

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
