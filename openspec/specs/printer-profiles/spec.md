# printer-profiles Specification

## Purpose
Describe printers as switchable profiles (built-in and user-defined), choose the current printer, and exchange profiles with PrusaSlicer.

## Requirements
### Requirement: Printer profile contents
A printer profile SHALL describe the machine: a name, an optional vendor, model and notes, the screen resolution in pixels (X × Y), the screen size in millimeters (width × depth), the maximum build height, mirroring of the output image along X and Y, the image orientation (landscape or portrait), the output file format, an optional file version of that format (see output-formats) and the resin options the machine does not support, each with the resin option the machine uses instead or none (none listed when missing in a file). Everything about how the printer runs a resin — blocked options and changed behaviour — SHALL be described in the printer profile. The built-in Anycubic profiles SHALL list: bottom light-off delay → light-off delay of the normal layers (their format has one wait for all layers); retract height 2 of the bottom and of the normal layers → the first lift height of that group (their format has no retract distances; the platform comes back the way it went up). The pixel size SHALL be derived from the screen size and resolution and shown with the profile. The printable plate area SHALL be the screen area, centered on the plate. Values SHALL be validated: resolution 1–32768 px per axis, screen size 1–1000 mm per axis, build height 1–1000 mm, a non-empty name; an invalid profile SHALL not be saved and the user SHALL see which field is invalid.

#### Scenario: Derived pixel size
- **WHEN** a profile has a 3840 × 2400 px screen of 134.4 × 84 mm
- **THEN** the pixel size is shown as 35 × 35 µm

#### Scenario: Invalid value
- **WHEN** the user enters a resolution of 0 and tries to save
- **THEN** the profile is not saved and the resolution field is marked with the reason

#### Scenario: Retract mirrors the lift on the Mono 4K
- **WHEN** a resin lifts the normal layers 10 mm slowly and 10 mm fast and sets retract height 2 to 5 mm, and the
  printer is the built-in Photon Mono 4K
- **THEN** retract height 2 is shown disabled and the estimate counts 10 mm fast and 10 mm slow when coming back

### Requirement: Built-in and user profiles
The application SHALL ship built-in printer profiles for the Anycubic printers of the binary family, with mirror X, landscape orientation and the format's default file version:

| Printer | Resolution (px) | Screen (mm) | Build height (mm) | Format |
|---|---|---|---|---|
| Photon Mono | 1620 × 2560 | 82.62 × 130.56 | 165 | `pwmo` |
| Photon Mono SE | 1620 × 2560 | 82.62 × 130.56 | 160 | `pwms` |
| Photon Mono SQ | 2400 × 2560 | 120 × 128 | 200 | `pmsq` |
| Photon Mono 4K | 3840 × 2400 | 134.4 × 84 | 165 | `pwma` |
| Photon Mono X | 3840 × 2400 | 192 × 120 | 245 | `pwmx` |
| Photon Mono X2 | 4096 × 2560 | 196.61 × 122.88 | 200 | `pmx2` |
| Photon Mono X 6K | 5760 × 3600 | 198.15 × 123.84 | 245 | `pwmb` |
| Photon Mono X 6Ks | 5760 × 3600 | 195.84 × 122.4 | 200 | `px6s` |
| Photon Mono 2 | 4096 × 2560 | 143.36 × 89.6 | 165 | `pm3n` |
| Photon Mono 4 | 9024 × 5120 | 153.408 × 87.04 | 165 | `pm4n` |
| Photon M3 | 4096 × 2560 | 163.84 × 102.4 | 180 | `pm3` |
| Photon M3 Plus | 5760 × 3600 | 198.15 × 123.84 | 245 | `pwmb` |
| Photon M3 Max | 6480 × 3600 | 298.08 × 165.6 | 300 | `pm3m` |
| Photon M3 Premium | 7680 × 4320 | 218.88 × 123.12 | 250 | `pm3r` |
| Photon Mono M5 | 11520 × 5120 | 218.88 × 122.88 | 200 | `pm5` |
| Photon Mono M5s | 11520 × 5120 | 218.88 × 122.88 | 200 | `pm5s` |
| Photon Mono M5s Pro | 13312 × 5120 | 223.642 × 126.976 | 200 | `m5sp` |
| Photon Ultra | 1280 × 720 | 102.4 × 57.6 | 165 | `dlp` |
| Photon D2 | 2560 × 1440 | 130.56 × 73.44 | 165 | `dl2p` |

The values SHALL match UVtools' PrusaSlicer printer profiles, credited in the source. Every built-in profile except the Photon Mono 4K SHALL be marked experimental (untested on the printer) in the printer list and the manager; the Photon Mono 4K SHALL stay the default. Built-in profiles SHALL be read-only; the user SHALL be able to duplicate one into a user profile. User profiles SHALL be stored as one human-readable JSON file per profile, with a format version, in the user's data directory (Linux: `~/.local/share/ResinTinker/profiles/printers/`). Unknown keys in a profile file SHALL be preserved when the profile is saved again. A file that cannot be read SHALL be skipped with a warning and SHALL not prevent the others from loading. Application updates SHALL never modify user profiles.

#### Scenario: Customize a built-in profile
- **WHEN** the user duplicates the built-in Mono 4K profile, renames it and changes the build height
- **THEN** a new user profile file exists and the built-in profile is unchanged

#### Scenario: Broken profile file
- **WHEN** one profile file in the directory contains invalid JSON
- **THEN** the other profiles are listed, and a warning names the broken file

#### Scenario: Experimental printer
- **WHEN** the user opens the printer drop-down
- **THEN** the Photon Mono 4K is listed plainly and the other Anycubic printers carry an "experimental" mark

### Requirement: Printer selection
The top bar SHALL show the current printer's full name on a drop-down list of all profiles, grouped by vendor (a vendor heading, then the profile names without the vendor; built-in experimental profiles marked "experimental", user profiles marked ✎), followed by "Manage printers…". The list SHALL be as wide as its longest entry, growing to the left from the selector at the window's right edge, and an entry that still does not fit SHALL show its full name on hover. Selecting a profile SHALL make it current immediately in every mode, without a restart. The current printer SHALL be remembered across restarts; if the remembered profile no longer exists, the built-in default SHALL be used. Switching printers SHALL not be an undo step and SHALL not modify the models.

#### Scenario: Switch on the fly
- **WHEN** the user selects another printer while models are on the plate
- **THEN** the plate is redrawn with the new size at once, the models keep their positions, and models that no longer fit are tinted red

#### Scenario: Remembered choice
- **WHEN** the user selects a user profile and restarts the application
- **THEN** that profile is current

#### Scenario: Deleted profile
- **WHEN** the remembered profile file was deleted between runs
- **THEN** the application starts with the built-in Anycubic Photon Mono 4K

#### Scenario: Grouped list
- **WHEN** the user opens the printer drop-down
- **THEN** "Anycubic" heads the Anycubic profiles, listed by name without "Anycubic", and the list's right edge lines up with the selector

### Requirement: Current printer drives the plate
The build plate drawn in the viewport, the build volume check, free-spot placement of new models, Arrange and "Fit to view" of an empty plate SHALL use the current printer's screen size and build height. Changing the current profile's dimensions (by saving it in the manager) SHALL apply in the same way as switching.

#### Scenario: Smaller printer
- **WHEN** the current printer is switched to one with a smaller screen
- **THEN** the volume check uses the smaller plate and Arrange lays out the models within it

### Requirement: Printer manager
"Manage printers…" SHALL open a non-modal window listing all profiles, with New, Duplicate and Delete, and the selected profile's fields, including a checklist of unsupported resin options, each ticked option with a choice of what the printer uses instead (another resin option or nothing, pre-filled with the usual counterpart) (a profile is renamed by editing its name). Built-in profiles SHALL be shown read-only, with Duplicate available. Edits to a user profile SHALL be kept in the window until the user chooses Save (validates and writes the file) or Revert; closing the window with unsaved edits SHALL ask whether to save, discard or keep editing. Deleting a profile SHALL ask for confirmation; deleting the current profile SHALL switch to the built-in default. User profile names SHALL be unique. The width of the profile list SHALL be adjustable by dragging the divider between the list and the editor.

#### Scenario: Edit and save
- **WHEN** the user changes the screen size of the current user profile and clicks Save
- **THEN** the file is written and the plate in the viewport takes the new size

#### Scenario: Unsaved edits on close
- **WHEN** the user closes the manager with unsaved edits
- **THEN** a dialog offers Save, Discard and Cancel

#### Scenario: Duplicate name
- **WHEN** the user renames a profile to the name of another user profile
- **THEN** the rename is refused with a message

#### Scenario: Unsupported option
- **WHEN** the user ticks "Bottom light-off delay" under unsupported resin options of a user profile and saves
- **THEN** with this printer current, the Slice panel shows that field disabled

### Requirement: PrusaSlicer import and export
The manager SHALL import printer profiles from PrusaSlicer INI files: a single exported configuration (with `printer_technology = SLA`) or a configuration bundle, from which every SLA printer section SHALL be offered for import. The import SHALL map `display_pixels_x/y`, `display_width/height`, `max_print_height`, `display_mirror_x/y`, `display_orientation`, `printer_settings_id` (or the section name) as the name, `printer_model`, `printer_notes`, and SHALL resolve `inherits` within the same bundle. Fields missing from the file SHALL take the defaults of the built-in default profile, and the user SHALL be told which fields were defaulted and which INI keys were ignored. Export SHALL write a PrusaSlicer INI that PrusaSlicer accepts as an SLA printer (including `printer_technology = SLA` and a rectangular `bed_shape` matching the screen); the output format SHALL be written as `sla_archive_format` when PrusaSlicer supports it (e.g. `pwmx`), and ResinTinker fields without a PrusaSlicer equivalent (such as the `.pwma` format or the vendor) SHALL be written as `; resintinker.<key> = <value>` comment lines and restored on import; import SHALL also read the `; resinforge.<key>` lines of files exported by ResinForge. When `printer_notes` contains UVtools' markers `FILEFORMAT_<EXT>` and `FILEVERSION_<N>`, the import SHALL take the output format and file version from them if the format is registered (a registered `sla_archive_format` or a `resintinker.output_format` comment takes precedence). Abstract bundle sections (names starting with `*`) SHALL not be offered. Importing a name that already exists SHALL create a uniquely suffixed name.

#### Scenario: Import a PrusaSlicer SLA printer
- **WHEN** the user imports an INI exported from PrusaSlicer for an SLA printer with a 2560 × 1440 px, 120.96 × 68.04 mm display
- **THEN** a user profile with that resolution and screen size is created and the user sees which fields were defaulted

#### Scenario: Round trip
- **WHEN** a profile is exported to INI and imported again
- **THEN** every field, including the output format, equals the original

#### Scenario: Not an SLA config
- **WHEN** the chosen file contains no SLA printer configuration
- **THEN** nothing is imported and the user is told why

#### Scenario: UVtools printer profile
- **WHEN** the user imports UVtools' "Anycubic Photon Mono 2.ini" (notes with `FILEFORMAT_PM3N` and `FILEVERSION_517`)
- **THEN** the profile's output format is `pm3n` with version 517, and the output format is not listed as defaulted

### Requirement: Profile switching responsiveness
Switching the current printer and saving a profile SHALL complete within one frame (16 ms) on the reference machine, independent of the number and size of the models on the plate, and SHALL not re-upload model vertex data. Profile listing at startup SHALL not delay the first frame noticeably (under 20 ms for 100 profiles).

#### Scenario: Switch with many models
- **WHEN** 20 models of 1 M triangles are on the plate and the user switches printers
- **THEN** the viewport shows the new plate in the next frame and no vertex data is uploaded

### Requirement: Built-in CTB printer
The system SHALL include a built-in experimental profile for the Elegoo Mars 2 Pro: 1620 × 2560 px, 82.62 × 130.56 mm, 160 mm build height, mirrored along X, output format `ctb` with the default file version (3). It SHALL be listed under the vendor "Elegoo" in the printer list. Its unsupported options SHALL come from the CTB file version (see output-formats); the profile itself SHALL list none.

#### Scenario: Select the Mars 2 Pro
- **WHEN** the user selects "Elegoo › Mars 2 Pro" in the printer list
- **THEN** the plate becomes 82.62 × 130.56 mm, the Slice panel shows "ctb v3 · experimental" next to Export, and the second lift stage fields are greyed out
