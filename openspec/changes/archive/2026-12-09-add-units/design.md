# Design

## Context

Values are stored in mm and mm/s everywhere (core, profiles, projects, file formats). Panels build their number
fields from `NumberField` with a unit label, decimals and a step. Rulers pick steps from a fixed mm list. The
Preferences object already carries settings with live preview (pending values, OK / Apply / Cancel).

## Decisions

### D1. Conversion at the edge
Only QML display and input convert. `Preferences` exposes `lengthUnit` ("mm" | "in"), `speedUnit` ("mm/s" |
"mm/min") and invokables `showLength(mm)`, `typedLength(v)`, `lengthLabel()`, `showSpeed(mmS)`, `typedSpeed(v)`,
`speedLabel()`, `lengthDecimals(mmDecimals)`, `lengthStep(mmStep)`, `speedDecimals(d)`, `speedStep(s)`. The maths
lives in `core/units.hpp` (Qt-free, unit-tested). A field keeps its min/max in stored units; the converted bounds are
computed the same way.

### D2. Rounding and steps
Inches: decimals = mm decimals + 1 (at least 3 for sizes), step = the mm step / 25.4 rounded to 1, 2 or 5 × 10ⁿ
(1 mm → 0.05 in, 0.1 mm → 0.005 in). mm/min: decimals = max(0, mm/s decimals − 1), step = mm/s step × 60 (0.1 mm/s →
6 mm/min). A typed value is converted back exactly (no rounding to display decimals before storing), so mm values
round-trip through a display in inches only when the user edits them.

### D3. Which lengths follow
Model and plate geometry follows the length unit (list in the proposal). Process values that every resin slicer gives
in mm stay in mm: layer height, lift/retract heights, compensations, pixel size (µm). Areas follow the length unit
(mm² / in²); volumes stay ml.

### D4. Rulers
Ruler steps come from a unit-specific list: mm 0.1 / 0.5 / 1 / 5 / 10 / 50; inches 0.01 / 0.05 / 0.1 / 0.5 / 1 / 2,
chosen by the same minimum label spacing. The origin stays the plate's front-left corner.

### D5. Settings
`units/length` and `units/speed` in the settings file, validated like the others (unknown → default).

## Risks / Trade-offs

- Mixed units on one panel (e.g. hole diameter in inches next to the layer height in mm) is deliberate (D3) and
  visible because every field shows its unit.
- Many panels change; the self-test walks one field of each kind and the rulers rather than every field.
