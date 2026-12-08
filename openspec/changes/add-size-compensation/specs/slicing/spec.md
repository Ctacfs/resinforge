## MODIFIED Requirements

### Requirement: Layer rasterization
The system SHALL slice all models on the plate, with their current placements, into layers of the current resin's layer height, from the plate (Z = 0) to the top of the highest model. Layer i SHALL be the cross-section at height (i + 0.5) × layer height. Each layer SHALL be a greyscale image at the current printer's resolution, the image covering the printer's screen centered on the plate, with pixel (0, 0) at the minimum X / minimum Y corner (image mirroring and orientation are applied at export, not here). A pixel SHALL be lit where the cross-section covers it, using the nonzero winding rule over all triangles of all models, so overlapping models and nested shells are filled correctly. Model parts outside the screen SHALL be clipped. The lit region of every layer SHALL be offset perpendicular to its outline by the resin's XY compensation (growing when positive, shrinking when negative, rounded at corners, so holes change opposite to outer sizes), and the bottom layers SHALL additionally shrink by the elephant foot compensation; the offset SHALL apply to models, supports and the raft, drain holes SHALL be cut after it at their nominal size, and with both values at 0 the layers SHALL be unchanged.

#### Scenario: Cube
- **WHEN** a 10 × 10 × 10 mm cube centered on the plate is sliced with 0.05 mm layers on the Mono 4K (35 µm pixels)
- **THEN** there are 200 layers and each layer has a lit square of about 286 × 286 pixels centered in the image

#### Scenario: Overlapping models
- **WHEN** two models overlap on the plate
- **THEN** the overlap is lit once (no hole) and the area counts once in the statistics

#### Scenario: XY compensation
- **WHEN** the 10 × 10 × 10 mm cube is sliced with an XY compensation of +0.1 mm
- **THEN** each layer's lit square is about 10.2 mm wide (within one pixel), and a 4 mm hole through the cube becomes
  about 3.8 mm wide

#### Scenario: Elephant foot
- **WHEN** the cube is sliced with 6 bottom layers and an elephant foot compensation of 0.2 mm
- **THEN** layers 1–6 are about 9.6 mm wide and layer 7 on is 10 mm wide

### Requirement: Slicing performance
On the reference machine (Ryzen 5 7500F) slicing a 1 M triangle model 50 mm tall at 0.05 mm (1000 layers) for the Mono 4K at anti-aliasing 4 SHALL take at most 10 s (at most 1.5 times the time without compensation when the XY or elephant foot compensation is set), and the sliced layers SHALL use at most 300 MB of memory. A benchmark SHALL track this.

#### Scenario: Benchmark
- **WHEN** the slicing benchmark runs on the reference machine
- **THEN** it reports the time and memory, both within the budget
