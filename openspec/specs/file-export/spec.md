# file-export Specification

## Purpose
Write sliced layers as printer files (Anycubic .pwma for the Photon Mono 4K), with the right encoding, header values, preview and orientation, in the background.

## Requirements
### Requirement: Layer encoding
Layer images SHALL be encoded with the Anycubic "PW0" 4-bit run-length encoding as implemented by UVtools: the grey level of a pixel is its 8-bit value shifted right by 4 (0–15); levels 0 and 15 are written as 2-byte runs (level in the top 4 bits, length up to 4095 in the lower 12 bits), levels 1–14 as 1-byte runs (level in the high nibble, length up to 15); longer runs are split and runs continue across rows. No checksum is appended. Fully dark and fully lit pixels SHALL stay 0 and 15. The colour table SHALL map the 16 levels as UVtools does for the file's anti-aliasing level.

#### Scenario: Run longer than 4095 pixels
- **WHEN** a lit run of 4900 pixels is encoded
- **THEN** it is written as two runs and decodes back to the same pixels

#### Scenario: Grey pixel
- **WHEN** a pixel has the 8-bit value 128
- **THEN** it is encoded as level 8 and decodes to 136 (8 × 17)

### Requirement: Orientation and mirroring at export
The exported layer images SHALL follow PrusaSlicer's SLA raster convention: the image is the plate seen from above with row 0 at the maximum Y, then mirrored horizontally when the printer profile's "mirror X" is set and vertically (cancelling the row flip) when "mirror Y" is set; portrait orientation rotates the image by 90°. The built-in Anycubic profiles SHALL mirror X, like PrusaSlicer's and UVtools' Anycubic profiles. The preview images SHALL show the plate from above (+Y up, not mirrored).

#### Scenario: Asymmetric part
- **WHEN** a part with a handle towards +X is exported for the built-in Mono 4K
- **THEN** the handle is on the low-column side of the file's layer images

### Requirement: Export flow
After slicing, the Slice panel SHALL offer *Export…* (disabled while slicing — automatic slicing included — and without a current result). When any check other than steep supports shows a warning, *Export…* SHALL first ask for confirmation, listing the warnings, with "Export anyway" and "Cancel"; Cancel SHALL write nothing. It SHALL then open a save dialog proposing the first model's name with the printer's extension, write the file in the background with progress and cancellation (a cancelled export leaves no file), and report success with the file name and size, or a readable error. Export SHALL be refused, with a message naming the format, when the current printer's output format is not in the output format registry.

#### Scenario: Export
- **WHEN** the user slices the mug and clicks *Export…* and confirms `leaf_mug.pwma`
- **THEN** the file is written and the panel shows "Saved leaf_mug.pwma (… MB)"

#### Scenario: Unsupported format
- **WHEN** the current printer profile says `goo`
- **THEN** *Export…* is disabled and the panel explains that `.goo` files cannot be written yet

#### Scenario: Export with warnings
- **WHEN** the slice has an unsupported island and the user clicks *Export…*
- **THEN** a confirmation lists "1 unsupported island"; "Export anyway" opens the save dialog and "Cancel" writes
  nothing

#### Scenario: Steep supports only
- **WHEN** the only warning is steep supports
- **THEN** *Export…* opens the save dialog without a confirmation

### Requirement: Export performance
On the reference machine, exporting 1000 Mono 4K layers SHALL take at most 3 s, and exporting 1000 Photon Mono M5s layers (11520 × 5120 px, version 518) at most 12 s.

#### Scenario: Benchmark
- **WHEN** the export benchmark writes 1000 sliced layers for each of the two printers
- **THEN** it reports times within the budgets

### Requirement: Anycubic binary files
The system SHALL write sliced layers in the Anycubic binary `ANYCUBIC` container used by Anycubic Photon Workshop and UVtools, for these formats and file versions (default first):

| Format | Printers | Versions |
|---|---|---|
| `pwmo` | Photon Mono | 516, 515 |
| `pwms` | Photon Mono SE | 516, 515 |
| `pmsq` | Photon Mono SQ | 516, 515 |
| `pwmx` | Photon Mono X | 516, 515 |
| `dlp` | Photon Ultra | 516, 515 |
| `pwma` | Photon Mono 4K | 516, 515 |
| `pm3` | Photon M3 | 516, 515 |
| `pm3m` | Photon M3 Max | 516, 515 |
| `pwmb` | Photon Mono X 6K / Photon M3 Plus | 516, 515, 517 |
| `pmx2` | Photon Mono X2 | 517, 515, 516 |
| `pm3r` | Photon M3 Premium | 517, 515, 516 |
| `dl2p` | Photon D2 | 517, 515, 516 |
| `pm3n` | Photon Mono 2 | 517 |
| `pm4n` | Photon Mono 4 | 517, 515, 516, 518 |
| `pm5` | Photon Mono M5 | 517 |
| `px6s` | Photon Mono X 6Ks | 517 |
| `pm5s` | Photon Mono M5s | 518 |
| `m5sp` | Photon Mono M5s Pro | 518 |

The file SHALL contain the header (pixel size, layer height, exposure, bottom exposure, light-off delay, bottom layer count, lift height and speed, retract speed, volume, layer count, anti-aliasing), a preview image of 224 × 168 pixels, the layer definitions (data address and length, lift, exposure, layer height and per-layer non-empty area) and the layer images; from version 516 the extra table with the per-group two-stage lift and retract values and the machine table (machine name, display size, build height, resolution, pixel size, the newest version the format supports, layer image format "pw0Img"); from version 517 the software table and the model table (the bounds of the lit area in millimeters, centered on the plate, and "no supports"); from version 518 the sub-layer definitions (one per layer, matching the layer definitions) and a second preview of 330 × 190 pixels. The header and layer definitions SHALL carry the total lift height (both stages); from version 516 the advanced mode flag SHALL be set when a second lift stage is used; version 515, which has no extra table, SHALL write the total lift height at the first-stage speed. The table count, table lengths and addresses SHALL follow UVtools' `AnycubicFile` implementation, credited in the source. Formats other than `pwma` SHALL be described to the user as experimental.

#### Scenario: Round trip
- **WHEN** a sliced model is exported in each format and each of its versions and the file is read back by ResinTinker's reader
- **THEN** version, layer count, header values, machine table and every layer image match the export (after the 16-level quantization)

#### Scenario: Opens in UVtools
- **WHEN** exported `.pwma` (516), `.pwmb` (516), `.pm3n` (517) and `.pm5s` (518) files are opened in UVtools
- **THEN** UVtools recognises the printer, and shows the same layer count, resolution, exposure and lift values and the layer images

#### Scenario: Two-stage lift in the file
- **WHEN** a model is exported with normal layers lifting 2 mm at 1 mm/s, then 4 mm at 4 mm/s
- **THEN** the file's header and layer definitions say 6 mm, the extra table holds both stages, the advanced mode flag
  is set, and reading the file back gives the same stages

#### Scenario: Version 518 tables
- **WHEN** a model with 300 layers is exported as `.pm5s`
- **THEN** the file has 11 tables, 300 sub-layer definitions with the same data addresses and lengths as the layer definitions, and a 330 × 190 second preview

### Requirement: CTB files
The system SHALL write sliced layers as Chitu CTB files (`.ctb`) in file versions 2, 3 and 4 (default 3), following UVtools' `ChituboxFile` implementation, credited in the source. The file SHALL contain the header (magic `0x12FD0086` for versions 2–3 and `0x12FD0106` for 4, bed size, total height, layer height, exposure, bottom exposure, light-off delay, bottom layer count, resolution, print time, mirroring, light PWM, encryption key), a 400 × 300 and a 200 × 125 preview, the print parameters (bottom and normal lift height and speed, retract speed, volume, bottom light-off delay, bottom layer count), the slicer info (machine name, anti-aliasing level, software version) and the layer definitions and images in CTB's 7-bit grey run-length encoding; from version 3 the extended layer definitions with the per-layer lift, retract, light-off and PWM values; from version 4 the second print parameter table (two-stage lift and retract, bottom retract speed, transition layers) and the disclaimer and reserved block that ChiTuBox writes. The encryption key SHALL be 0 (layer data not encrypted). Encrypted CTB SHALL NOT be written. The `.ctb` format SHALL be described to the user as experimental.

#### Scenario: Round trip
- **WHEN** a sliced model is exported as `.ctb` in versions 2, 3 and 4 and read back by ResinTinker's reader
- **THEN** version, magic, layer count, header and print parameter values and every layer image match the export (at 7-bit grey: value `>> 1`)

#### Scenario: Opens in UVtools
- **WHEN** the exported `.ctb` files of each version are opened in UVtools and re-encoded by it
- **THEN** they open without errors, show the Elegoo Mars 2 Pro, the right resolution, layer count and exposure, and UVtools' re-encoded file has the same layer images and layer definitions

#### Scenario: Not encrypted
- **WHEN** a `.ctb` file is exported
- **THEN** its encryption key field is 0 and its layer data decodes without any key
