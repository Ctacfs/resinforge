## ADDED Requirements

### Requirement: Anycubic PWMA file
The system SHALL write sliced layers as an Anycubic `.pwma` file for the Photon Mono 4K, in the `ANYCUBIC` container used by Anycubic Photon Workshop and UVtools, file version 516 by default (515 selectable). The file SHALL contain the header (pixel size, layer height, exposure, bottom exposure, light-off delay, bottom layer count, lift height and speed, retract speed, volume, layer count, anti-aliasing), a preview image of 224 × 168 pixels, the layer definitions (data address and length, lift, exposure, layer height and per-layer non-empty area) and the layer images, and for version 516 the extra and machine tables with the per-group lift and retract values and the machine name "Photon Mono 4K". The layout SHALL follow UVtools' `AnycubicFile` implementation, credited in the source.

#### Scenario: Round trip
- **WHEN** a sliced model is exported and the file is read back by ResinForge's reader
- **THEN** layer count, header values and every layer image match the export (after the 16-level quantization)

#### Scenario: Opens in UVtools
- **WHEN** an exported `.pwma` is opened in UVtools
- **THEN** UVtools shows the same layer count, resolution, exposure and lift values and the layer images

### Requirement: Layer encoding
Layer images SHALL be encoded with the Anycubic 4-bit run-length encoding: each run stores a grey level in the high nibble (the 8-bit value divided by 16, rounded, clamped to 15) and its length in 12 bits (at most 4095 pixels per run, longer runs split), followed by the encoding's 16-bit CRC as expected by the printer. Fully dark and fully lit pixels SHALL stay 0 and 15 (no anti-aliasing loss on solid areas).

#### Scenario: Run longer than 4095 pixels
- **WHEN** a layer row of 3840 dark pixels is followed by more dark rows
- **THEN** the dark area is written as runs of at most 4095 pixels and decodes back to the same pixels

### Requirement: Orientation and mirroring at export
Export SHALL apply the printer profile's mirroring (X, Y) and image orientation to the layer images and the preview, so that the printed part matches the plate layout seen in ResinForge.

#### Scenario: Mirrored printer
- **WHEN** the printer profile has "mirror X" enabled
- **THEN** the exported layer images are mirrored horizontally relative to the sliced layers

### Requirement: Export flow
After slicing, the Slice panel SHALL offer *Export…* (disabled while slicing, without a result or with an outdated result). It SHALL open a save dialog proposing the first model's name with the printer's extension, write the file in the background with progress and cancellation (a cancelled export leaves no file), and report success with the file name and size, or a readable error. Export SHALL be refused, with a message naming the format, when the current printer's output format cannot be written by ResinForge.

#### Scenario: Export
- **WHEN** the user slices the mug and clicks *Export…* and confirms `leaf_mug.pwma`
- **THEN** the file is written and the panel shows "Saved leaf_mug.pwma (… MB)"

#### Scenario: Unsupported format
- **WHEN** the current printer profile says `pwmb`
- **THEN** *Export…* explains that `.pwmb` is not supported yet and suggests `pwma` for the Photon Mono 4K

### Requirement: Export performance
On the reference machine, exporting 1000 Mono 4K layers SHALL take at most 3 s.

#### Scenario: Benchmark
- **WHEN** the export benchmark writes 1000 sliced layers
- **THEN** it reports a time within the budget
