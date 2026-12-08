# units Specification

## Purpose
How lengths and speeds are shown and typed: millimeters or inches, mm/s or mm/min, while profiles, projects and files keep millimeters and mm/s.

## Requirements

### Requirement: Display units
The system SHALL show and accept lengths in millimeters or inches and speeds in mm/s or mm/min, as chosen in the
preferences, while storing millimeters and mm/s in profiles, projects, exported files and exchanged files. Lengths of
models, the plate, supports and hollowing (Transform position, size and Arrange spacing, the model spacing preference,
the printer's screen size and build height, layer slider labels, layer preview rulers, cursor readout and status
line, the section under the cursor, support and hollowing settings) SHALL follow the length unit; areas SHALL follow
it as mm² or in². Layer height, lift and retract heights, XY and elephant foot compensation and the pixel size SHALL
stay in millimeters (µm). The lift and retract speeds SHALL follow the speed unit. Every field SHALL show its unit.
A typed value SHALL be converted back without rounding to the displayed decimals.

#### Scenario: Inches in Transform
- **WHEN** the length unit is inches and a model 25.4 mm wide is selected
- **THEN** the Transform panel shows its width as 1 in, and typing 2 makes it 50.8 mm wide

#### Scenario: mm/min in the Slice panel
- **WHEN** the speed unit is mm/min and the resin's normal lift speed is 2 mm/s
- **THEN** the field shows 120 mm/min, and typing 90 stores 1.5 mm/s

#### Scenario: Process values stay in millimeters
- **WHEN** the length unit is inches
- **THEN** the layer height, lift heights and compensations are still shown in mm

#### Scenario: Files keep millimeters
- **WHEN** a resin is saved while the units are inches and mm/min
- **THEN** its file holds the same millimeter and mm/s values as with the default units

### Requirement: Rulers in the chosen unit
The layer preview's rulers SHALL be graduated in the length unit, from the plate's front-left corner, with steps that
keep labels apart (inches: 0.01, 0.05, 0.1, 0.5, 1 or 2 in).

#### Scenario: Ruler in inches
- **WHEN** the length unit is inches and the whole plate of the Mono 4K is in view
- **THEN** the top ruler is labelled in inches up to about 5.3 in
