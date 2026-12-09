## MODIFIED Requirements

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
