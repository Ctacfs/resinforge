## MODIFIED Requirements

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
