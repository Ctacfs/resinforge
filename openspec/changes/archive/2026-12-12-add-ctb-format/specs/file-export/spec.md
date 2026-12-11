## ADDED Requirements

### Requirement: CTB files
The system SHALL write sliced layers as Chitu CTB files (`.ctb`) in file versions 2, 3 and 4 (default 3), following UVtools' `ChituboxFile` implementation, credited in the source. The file SHALL contain the header (magic `0x12FD0086` for versions 2–3 and `0x12FD0106` for 4, bed size, total height, layer height, exposure, bottom exposure, light-off delay, bottom layer count, resolution, print time, mirroring, light PWM, encryption key), a 400 × 300 and a 200 × 125 preview, the print parameters (bottom and normal lift height and speed, retract speed, volume, bottom light-off delay, bottom layer count), the slicer info (machine name, anti-aliasing level, software version) and the layer definitions and images in CTB's 7-bit grey run-length encoding; from version 3 the extended layer definitions with the per-layer lift, retract, light-off and PWM values; from version 4 the second print parameter table (two-stage lift and retract, bottom retract speed, transition layers) and the disclaimer and reserved block that ChiTuBox writes. The encryption key SHALL be 0 (layer data not encrypted). Encrypted CTB SHALL NOT be written. The `.ctb` format SHALL be described to the user as experimental.

#### Scenario: Round trip
- **WHEN** a sliced model is exported as `.ctb` in versions 2, 3 and 4 and read back by ResinForge's reader
- **THEN** version, magic, layer count, header and print parameter values and every layer image match the export (at 7-bit grey: value `>> 1`)

#### Scenario: Opens in UVtools
- **WHEN** the exported `.ctb` files of each version are opened in UVtools and re-encoded by it
- **THEN** they open without errors, show the Elegoo Mars 2 Pro, the right resolution, layer count and exposure, and UVtools' re-encoded file has the same layer images and layer definitions

#### Scenario: Not encrypted
- **WHEN** a `.ctb` file is exported
- **THEN** its encryption key field is 0 and its layer data decodes without any key
