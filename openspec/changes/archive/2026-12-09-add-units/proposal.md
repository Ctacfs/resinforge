# Proposal

## Why

ResinForge shows every length in millimeters and every speed in mm/s. ChituBox and Anycubic Photon Workshop give
lift and retract speeds in mm/min, so values copied from a resin maker's table (usually written for those programs)
have to be divided by 60 by hand. Users who model in inches want to see model sizes and positions in inches.

## What Changes

- A new Preferences section **Units**:
  - **Length**: millimeters (default) or inches;
  - **Speed**: mm/s (default) or mm/min.
  Like the other preferences, a change shows at once (live preview, OK / Apply / Cancel) and is remembered.
- **Display and input only**: profiles, projects, exported files and the PrusaSlicer exchange keep millimeters and
  mm/s; the panels convert when showing a value and when the user types one.
- **Speeds** in the chosen unit: the lift and retract speeds of the Slice panel (both stages, bottom and normal).
- **Lengths** in the chosen unit where they describe models and the plate: Transform (position, size, Arrange
  spacing), the Models preferences spacing, the printer manager (screen size, build height), layer slider labels and
  the layer preview's rulers, cursor readout and status line, the section under the cursor (height; area in in²),
  support settings and hollowing settings (wall, hole diameter and depth, offsets, infill sizes).
- **Kept in millimeters (µm) whatever the choice**, as all resin slicers do: layer height, lift and retract heights,
  XY and elephant foot compensation, pixel size. Their labels keep saying mm.
- Volumes stay in ml.

## Capabilities

### New Capabilities

- `units`: display units for lengths and speeds (conversion, which values follow, input, rounding, rulers).

### Modified Capabilities

- `preferences`: Preferences window (new Units section).

## Impact

- `src/core/units.hpp` (Qt-free conversion, nice ruler steps), `SettingsStore` (`units/length`, `units/speed`),
  `Preferences` (QML: unit properties and convert/label helpers), panels: `SlicePanel`, `TransformPanel`,
  `SupportPanel`, `HollowPanel`, `PrinterManager`, `ModelsPage`, `LayerRulers`, `LayerRangeSlider`, `Main.qml`
  status lines; new `UnitsPage.qml`.
- Tests: core conversion and steps, settings round trip, GUI self-test (inch and mm/min display, typed values stored
  in mm and mm/s, rulers in inches, persistence, no change to saved profiles).
