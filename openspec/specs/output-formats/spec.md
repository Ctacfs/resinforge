# output-formats Specification

## Purpose
Output file formats the slicer can write: a registry of formats with their printers, file versions and default version, and one writer per format family.

## Requirements
### Requirement: Output format registry
The system SHALL keep one registry of writable output formats. Each entry SHALL have an id (the file extension without the dot, lower case), a display name naming the printers that use it, a format family, the file versions it can be written in and the default version. Each family SHALL have one writer that writes a sliced result for any format of the family in a background job with progress and cancellation, and a reader that reads the files back for checks. The export, the export blocker, the printer manager's list of output formats and PrusaSlicer import SHALL look formats up in the registry only; no other code SHALL depend on a particular family. Adding a format to an existing family SHALL need only a registry entry.

#### Scenario: Format list
- **WHEN** the user opens the output format selector in the printer manager
- **THEN** it lists every registered format with its extension and printer names, e.g. "pwmb — Photon Mono X 6K / Photon M3 Plus"

#### Scenario: Unknown format
- **WHEN** a user profile names the output format `goo`, which is not registered
- **THEN** the profile is kept and shown with `goo`, and export is refused with a message that `.goo` cannot be written yet

### Requirement: File version of a format
A printer profile MAY name a file version for its output format; without one, the format's default version SHALL be used. A version the format does not support SHALL be reported as a validation error of the profile. The version used SHALL be shown in the Slice panel next to the export button.

#### Scenario: Default version
- **WHEN** the current printer is the built-in Photon Mono 2 without a version set
- **THEN** export writes a `.pm3n` file of version 517 and the Slice panel shows "pm3n v517"

#### Scenario: Unsupported version
- **WHEN** the user sets version 518 on a profile with the `pwma` format and saves
- **THEN** the profile is not saved and the version field says that `pwma` supports 515 and 516

### Requirement: Options a file version cannot carry
A format MAY declare, per file version, the resin options its files cannot store, each with the option used instead or none. These SHALL be added to the current printer profile's own unsupported resin options for the profile's effective file version (the profile's entry wins when both name an option), and SHALL apply wherever unsupported options do: greyed out in the Slice panel with the reason, replaced in the time estimate and in the exported file. Changing the profile's file version SHALL update them at once.

#### Scenario: CTB version 3
- **WHEN** the current printer writes `.ctb` version 3 and the resin lifts 5 mm slowly and 5 mm fast
- **THEN** the second lift stage fields are greyed out with "CTB v3 files cannot store this", the estimate uses a one-stage 5 mm lift, and the file has a 5 mm lift

#### Scenario: Switch to version 4
- **WHEN** the user sets the printer's file version to 4 and saves
- **THEN** the second lift stage fields become editable and the estimate counts both stages
