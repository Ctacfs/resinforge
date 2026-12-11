# slicing Specification

## Purpose
Turn the models on the plate into anti-aliased layer images for the current printer and resin, in the background, with a layer preview and print statistics.

## Requirements
### Requirement: Layer rasterization
The system SHALL slice all models on the plate, with their current placements, into layers of the current resin's layer height, from the plate (Z = 0) to the top of the highest model. Layer i SHALL be the cross-section at height (i + 0.5) × layer height. Each layer SHALL be a greyscale image at the current printer's resolution, the image covering the printer's screen centered on the plate, with pixel (0, 0) at the minimum X / minimum Y corner (image mirroring and orientation are applied at export, not here). A pixel SHALL be lit where the cross-section covers it, using the nonzero winding rule over all triangles of all models, so overlapping models and nested shells are filled correctly. Model parts outside the screen SHALL be clipped. The lit region of every layer SHALL be offset perpendicular to its outline by the resin's XY compensation (growing when positive, shrinking when negative, rounded at corners, so holes change opposite to outer sizes), and the bottom layers SHALL additionally shrink by the elephant foot compensation; the offset SHALL apply to models, supports and the raft, drain holes SHALL be cut after it at their nominal size, and with both values at 0 the layers SHALL be unchanged. Layers at the top where no pixel reaches 1/16 coverage (grey value 16, the coarsest step of the output formats) SHALL be dropped, so a print does not end with layers that come out empty in the file.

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

#### Scenario: Sub-pixel top
- **WHEN** a model's top is a point whose last layer covers less than 1/16 of any pixel
- **THEN** that layer is dropped and the print ends with the layer below

### Requirement: Anti-aliasing
With anti-aliasing level 1 pixels SHALL be either off (0) or fully lit (255). With level 2, 4 or 8 a pixel's grey value SHALL be proportional to the fraction of the pixel covered by the cross-section, sampled with at least that many sub-rows per pixel and exact horizontal coverage, so that edges get intermediate values.

#### Scenario: Half-covered pixel
- **WHEN** a cross-section edge runs vertically through the middle of a pixel column at anti-aliasing 4
- **THEN** those pixels have a value of about 128

### Requirement: Slicing job
Slicing SHALL run in the background on all CPU cores with a progress indication and SHALL be cancellable at any time; the interface (including the 3D view) SHALL stay responsive. Starting a new slice SHALL cancel a running one. In the Slice mode slicing SHALL start automatically: on entering the mode when there is no current result, and after a change that outdates the result once the value is committed (Enter or leaving a field; lists and buttons at once), debounced so that quick successive changes slice once; there SHALL be no Slice button while a result is current or being made. After the user cancels, no automatic slicing SHALL start until the next relevant change, and the panel SHALL show "Not sliced" with a Slice button. The result SHALL be marked outdated when models are added, removed or transformed, when the printer changes, or when the resin's layer height or anti-aliasing changes; exposure and motion changes SHALL only update the statistics. Slicing an empty plate SHALL be refused with a message.

#### Scenario: Cancel
- **WHEN** the user clicks Cancel while slicing
- **THEN** slicing stops within 200 ms and no partial result is shown

#### Scenario: Outdated result
- **WHEN** the user moves a model after slicing and comes back to the Slice mode
- **THEN** slicing starts automatically and the new result replaces the old one

#### Scenario: Slice on entering
- **WHEN** the user switches to the Slice mode with models on the plate and no current result
- **THEN** slicing starts without a click, with progress and Cancel

#### Scenario: Re-slice on commit
- **WHEN** the user types a new layer height in the Slice mode
- **THEN** nothing is sliced while typing, and slicing starts once after Enter or leaving the field

#### Scenario: Cancel holds automatic slicing
- **WHEN** the user cancels an automatic slice
- **THEN** the panel shows "Not sliced" with a Slice button, and no slicing starts until the next relevant change or
  the click

#### Scenario: Exposure change
- **WHEN** the user changes the normal exposure after slicing
- **THEN** the result stays valid and the estimated print time is updated

### Requirement: Layer preview
After slicing, the Slice mode SHALL offer a 2D view of the selected layer's image replacing the 3D view while active, with a vertical layer slider on the viewport's right edge in the place of the 3D view's layer range slider (one handle over the sliced layers; dragged, stepped with the wheel over it, and with the arrow keys and PgUp/PgDn), whose label and the view's info line show the time at which the layer is finished ("after … of …", from the print time model), with zoom towards the cursor, panning, nearest-neighbour pixels at high zoom, the plate outline, the layer number, its height and its lit area, and rulers along the top and left edges in mm from the plate's front-left corner (X to the right, Y up as on the plate) that follow zoom and pan with readable tick steps and mark the cursor position, whose X and Y in mm are shown where the rulers meet. The user SHALL be able to switch back to the 3D view at any time.

#### Scenario: Browse layers
- **WHEN** the user drags the layer slider on the viewport's right edge
- **THEN** the 2D view shows the image of each selected layer without visible delay

#### Scenario: Measure on a layer
- **WHEN** the user points at a feature of a layer in the preview, zoomed in
- **THEN** the rulers show finer ticks, mark the cursor on both edges, and the corner shows its X and Y in mm from the
  plate's front-left corner

#### Scenario: Time to a layer
- **WHEN** the preview shows layer 10 of 100 with 6 bottom layers (35 s, lift 8 mm at 1 mm/s), normal 2.5 s with 6 mm
  at 2 mm/s, retract 3 mm/s, light-off 1.0 / 0.5 s, no transition layers
- **THEN** the label shows the time after 6 × (35 + 1 + 8 + 8/3) + 4 × (2.5 + 0.5 + 3 + 2) seconds, of the total print
  time

### Requirement: Print statistics
After slicing, the panel SHALL show the number of layers, the total height, the resin volume (sum over layers of the lit pixel coverage × pixel area × layer height, in ml), the largest layer area and the estimated print time. The time estimate SHALL sum, per layer, the exposure (bottom, transition stepping linearly from bottom to normal, normal), the light-off delay, and the lift and retract movement times (up: the first lift height at the lift speed, then lift height 2 at lift speed 2; down: the rest of the total lift at the retract speed, then retract height 2 at retract speed 2), with the replacements of the current printer profile applied. A bottom option the current printer does not support SHALL count as its normal counterpart (light-off delay, lift height, lift speed). The same per-layer times summed up to a layer SHALL give the time at which that layer is finished; the print time is that of the last layer.

#### Scenario: Print time
- **WHEN** 100 layers are sliced with 6 bottom layers (35 s, lift 8 mm at 1 mm/s), normal 2.5 s with 6 mm at 2 mm/s, retract 3 mm/s, light-off 1.0 / 0.5 s, no transition layers
- **THEN** the estimate equals 6 × (35 + 1 + 8 + 8/3) + 94 × (2.5 + 0.5 + 3 + 2) seconds

#### Scenario: Unsupported bottom light-off delay
- **WHEN** the resin has a bottom light-off delay of 5 s and a normal one of 1 s, with 6 bottom layers, on the Photon
  Mono 4K
- **THEN** the estimate counts 1 s of light-off for every layer, bottom layers included

#### Scenario: Two-stage lift time
- **WHEN** normal layers lift 2 mm at 1 mm/s, then 4 mm at 4 mm/s, and come back 4 mm at 5 mm/s, then 2 mm at 2 mm/s,
  on a printer that supports all of it
- **THEN** each normal layer's movement takes 2 + 1 + 0.8 + 1 = 4.8 s

### Requirement: Slicing performance
On the reference machine (Ryzen 5 7500F) slicing a 1 M triangle model 50 mm tall at 0.05 mm (1000 layers) for the Mono 4K at anti-aliasing 4 SHALL take at most 10 s (at most 2.5 times the time without compensation when the XY or elephant foot compensation is set), and the sliced layers SHALL use at most 300 MB of memory. A benchmark SHALL track this.

#### Scenario: Benchmark
- **WHEN** the slicing benchmark runs on the reference machine
- **THEN** it reports the time and memory, both within the budget
