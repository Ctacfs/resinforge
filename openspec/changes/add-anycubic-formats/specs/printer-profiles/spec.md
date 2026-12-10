## MODIFIED Requirements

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

The values SHALL match UVtools' PrusaSlicer printer profiles, credited in the source. Every built-in profile except the Photon Mono 4K SHALL be marked experimental (untested on the printer) in the printer list and the manager; the Photon Mono 4K SHALL stay the default. Built-in profiles SHALL be read-only; the user SHALL be able to duplicate one into a user profile. User profiles SHALL be stored as one human-readable JSON file per profile, with a format version, in the user's data directory (Linux: `~/.local/share/ResinForge/profiles/printers/`). Unknown keys in a profile file SHALL be preserved when the profile is saved again. A file that cannot be read SHALL be skipped with a warning and SHALL not prevent the others from loading. Application updates SHALL never modify user profiles.

#### Scenario: Customize a built-in profile
- **WHEN** the user duplicates the built-in Mono 4K profile, renames it and changes the build height
- **THEN** a new user profile file exists and the built-in profile is unchanged

#### Scenario: Broken profile file
- **WHEN** one profile file in the directory contains invalid JSON
- **THEN** the other profiles are listed, and a warning names the broken file

#### Scenario: Experimental printer
- **WHEN** the user opens the printer drop-down
- **THEN** the Photon Mono 4K is listed plainly and the other Anycubic printers carry an "experimental" mark

### Requirement: PrusaSlicer import and export
The manager SHALL import printer profiles from PrusaSlicer INI files: a single exported configuration (with `printer_technology = SLA`) or a configuration bundle, from which every SLA printer section SHALL be offered for import. The import SHALL map `display_pixels_x/y`, `display_width/height`, `max_print_height`, `display_mirror_x/y`, `display_orientation`, `printer_settings_id` (or the section name) as the name, `printer_model`, `printer_notes`, and SHALL resolve `inherits` within the same bundle. Fields missing from the file SHALL take the defaults of the built-in default profile, and the user SHALL be told which fields were defaulted and which INI keys were ignored. Export SHALL write a PrusaSlicer INI that PrusaSlicer accepts as an SLA printer (including `printer_technology = SLA` and a rectangular `bed_shape` matching the screen); the output format SHALL be written as `sla_archive_format` when PrusaSlicer supports it (e.g. `pwmx`), and ResinForge fields without a PrusaSlicer equivalent (such as the `.pwma` format or the vendor) SHALL be written as `; resinforge.<key> = <value>` comment lines and restored on import. When `printer_notes` contains UVtools' markers `FILEFORMAT_<EXT>` and `FILEVERSION_<N>`, the import SHALL take the output format and file version from them if the format is registered (a registered `sla_archive_format` or a `resinforge.output_format` comment takes precedence). Abstract bundle sections (names starting with `*`) SHALL not be offered. Importing a name that already exists SHALL create a uniquely suffixed name.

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
