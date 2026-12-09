# file-export Specification

## Purpose
Write sliced layers as printer files (Anycubic .pwma for the Photon Mono 4K), with the right encoding, header values, preview and orientation, in the background.

## Requirements
### Requirement: Anycubic PWMA file
The system SHALL write sliced layers as an Anycubic `.pwma` file for the Photon Mono 4K, in the `ANYCUBIC` container used by Anycubic Photon Workshop and UVtools, file version 516 by default (515 selectable). The file SHALL contain the header (pixel size, layer height, exposure, bottom exposure, light-off delay, bottom layer count, lift height and speed, retract speed, volume, layer count, anti-aliasing), a preview image of 224 × 168 pixels, the layer definitions (data address and length, lift, exposure, layer height and per-layer non-empty area) and the layer images, and for version 516 the extra and machine tables with the per-group two-stage lift and retract values and the machine name "Photon Mono 4K". The header and layer definitions SHALL carry the total lift height (both stages); version 516 SHALL set the advanced mode flag when a second lift stage is used; version 515, which has no extra table, SHALL write the total lift height at the first-stage speed. The layout SHALL follow UVtools' `AnycubicFile` implementation, credited in the source.

#### Scenario: Round trip
- **WHEN** a sliced model is exported and the file is read back by ResinForge's reader
- **THEN** layer count, header values and every layer image match the export (after the 16-level quantization)

#### Scenario: Opens in UVtools
- **WHEN** an exported `.pwma` is opened in UVtools
- **THEN** UVtools shows the same layer count, resolution, exposure and lift values and the layer images

#### Scenario: Two-stage lift in the file
- **WHEN** a model is exported with normal layers lifting 2 mm at 1 mm/s, then 4 mm at 4 mm/s
- **THEN** the file's header and layer definitions say 6 mm, the extra table holds both stages, the advanced mode flag
  is set, and reading the file back gives the same stages

### Requirement: Layer encoding
Layer images SHALL be encoded with the Anycubic "PW0" 4-bit run-length encoding as implemented by UVtools: the grey level of a pixel is its 8-bit value shifted right by 4 (0–15); levels 0 and 15 are written as 2-byte runs (level in the top 4 bits, length up to 4095 in the lower 12 bits), levels 1–14 as 1-byte runs (level in the high nibble, length up to 15); longer runs are split and runs continue across rows. No checksum is appended. Fully dark and fully lit pixels SHALL stay 0 and 15. The colour table SHALL map the 16 levels as UVtools does for the file's anti-aliasing level.

#### Scenario: Run longer than 4095 pixels
- **WHEN** a lit run of 4900 pixels is encoded
- **THEN** it is written as two runs and decodes back to the same pixels

#### Scenario: Grey pixel
- **WHEN** a pixel has the 8-bit value 128
- **THEN** it is encoded as level 8 and decodes to 136 (8 × 17)

### Requirement: Orientation and mirroring at export
The exported layer images SHALL follow PrusaSlicer's SLA raster convention: the image is the plate seen from above with row 0 at the maximum Y, then mirrored horizontally when the printer profile's "mirror X" is set and vertically (cancelling the row flip) when "mirror Y" is set; portrait orientation rotates the image by 90°. The built-in Photon Mono 4K profile SHALL mirror X, like PrusaSlicer's Anycubic profiles. The preview image SHALL show the plate from above (+Y up, not mirrored).

#### Scenario: Asymmetric part
- **WHEN** a part with a handle towards +X is exported for the built-in Mono 4K
- **THEN** the handle is on the low-column side of the file's layer images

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

### Requirement: Export performance
On the reference machine, exporting 1000 Mono 4K layers SHALL take at most 3 s.

#### Scenario: Benchmark
- **WHEN** the export benchmark writes 1000 sliced layers
- **THEN** it reports a time within the budget
