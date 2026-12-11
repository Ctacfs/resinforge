# Spec Delta

## Purpose
The registry of output formats ResinForge can write: each format's file extension, family, file versions and default version, and how export, the printer manager and profile import find a format.

## ADDED Requirements

### Requirement: Output format registry
The system SHALL keep one registry of writable output formats. Each entry SHALL have an id (the file extension without the dot, lower case), a display name naming the printers that use it, a format family, the file versions it can be written in and the default version. Each family SHALL have one writer that writes a sliced result for any format of the family in a background job with progress and cancellation, and a reader that reads the files back for checks. The export, the export blocker, the printer manager's list of output formats and PrusaSlicer import SHALL look formats up in the registry only; no other code SHALL depend on a particular family. Adding a format to an existing family SHALL need only a registry entry.

#### Scenario: Format list
- **WHEN** the user opens the output format selector in the printer manager
- **THEN** it lists every registered format with its extension and printer names, e.g. "pwmb — Photon Mono X 6K / Photon M3 Plus"

#### Scenario: Unknown format
- **WHEN** a user profile names the output format `ctb`, which is not registered
- **THEN** the profile is kept and shown with `ctb`, and export is refused with a message that `.ctb` cannot be written yet

### Requirement: File version of a format
A printer profile MAY name a file version for its output format; without one, the format's default version SHALL be used. A version the format does not support SHALL be reported as a validation error of the profile. The version used SHALL be shown in the Slice panel next to the export button.

#### Scenario: Default version
- **WHEN** the current printer is the built-in Photon Mono 2 without a version set
- **THEN** export writes a `.pm3n` file of version 517 and the Slice panel shows "pm3n v517"

#### Scenario: Unsupported version
- **WHEN** the user sets version 518 on a profile with the `pwma` format and saves
- **THEN** the profile is not saved and the version field says that `pwma` supports 515 and 516
