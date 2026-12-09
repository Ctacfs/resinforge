## MODIFIED Requirements

### Requirement: Export flow
After slicing, the Slice panel SHALL offer *Export…* (disabled while slicing — automatic slicing included — and without a current result). When any check other than steep supports shows a warning, *Export…* SHALL first ask for confirmation, listing the warnings, with "Export anyway" and "Cancel"; Cancel SHALL write nothing. It SHALL then open a save dialog proposing the first model's name with the printer's extension, write the file in the background with progress and cancellation (a cancelled export leaves no file), and report success with the file name and size, or a readable error. Export SHALL be refused, with a message naming the format, when the current printer's output format cannot be written by ResinForge.

#### Scenario: Export
- **WHEN** the user slices the mug and clicks *Export…* and confirms `leaf_mug.pwma`
- **THEN** the file is written and the panel shows "Saved leaf_mug.pwma (… MB)"

#### Scenario: Unsupported format
- **WHEN** the current printer profile says `pwmb`
- **THEN** *Export…* explains that `.pwmb` is not supported yet and suggests `pwma` for the Photon Mono 4K

#### Scenario: Export with warnings
- **WHEN** the slice has an unsupported island and the user clicks *Export…*
- **THEN** a confirmation lists "1 unsupported island"; "Export anyway" opens the save dialog and "Cancel" writes
  nothing

#### Scenario: Steep supports only
- **WHEN** the only warning is steep supports
- **THEN** *Export…* opens the save dialog without a confirmation
