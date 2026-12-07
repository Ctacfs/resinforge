## ADDED Requirements

### Requirement: Infill settings
Every model SHALL have infill settings: an Infill switch (off by default), a cell size (default 8 mm, 3–30 mm, step
0.5), a strut diameter (default 1.2 mm, 0.5–5 mm, step 0.1) and a Cross braces switch (on by default). The Hollow
panel SHALL show them in an Infill section for the selected model while its Hollow switch is on, with an estimate of
the share of the cavity volume the lattice fills. Changes SHALL be undoable (one step per edit) and SHALL mark the
slice outdated. Turning Hollow off SHALL keep the infill settings; they apply again when Hollow is turned on.

#### Scenario: Turn infill on
- **WHEN** the user turns Infill on for a hollowed model with the default values
- **THEN** the panel shows 8 mm, 1.2 mm, Cross braces on and an estimate of about 12 %, and Ctrl+Z turns it off again

#### Scenario: Pillars only
- **WHEN** the user turns Cross braces off
- **THEN** the estimate drops to about 2 %

### Requirement: Infill in slices
Slicing SHALL fill the cavity of every hollowed model with Infill on with a lattice: vertical pillars of the strut
diameter on a square grid with the cell size, aligned with the plate X and Y axes and anchored to the center of the
model's bounds (moving the model moves the lattice with it), and, with Cross braces on, struts at 45° in the vertical
planes through neighbouring pillars, crossing between nodes one cell apart horizontally and vertically. The lattice
SHALL be lit only inside the cavity and SHALL join the wall. Drain holes and channels SHALL cut through the lattice.
A lattice pixel SHALL be kept only when it is supported from below by the wall or by kept lattice (within one cavity
grid cell), so the lattice never creates islands; pieces left hanging (for example above a hole that cut a pillar)
SHALL be dropped. The island check, the trapped resin check, resin volume and print time SHALL include the lattice.

#### Scenario: Pillars in a layer
- **WHEN** a hollowed 40 mm cube with the default infill is sliced
- **THEN** a layer through its middle shows the wall ring plus pillar dots 8 mm apart of about 1.2 mm diameter and
  brace sections, and the lit area of the cavity is within 3 % of the analytic lattice area at that height

#### Scenario: No islands from the lattice
- **WHEN** a lifted, supported, hollowed sphere with infill and a drain hole on its bottom is checked for islands
- **THEN** no island is reported inside the cavity apart from those reported for the same model without infill

#### Scenario: Holes cut the lattice
- **WHEN** a drain hole's cylinder crosses a pillar
- **THEN** the pixels inside the hole cylinder are dark in every layer and the trapped resin check still finds the
  cavity open

## MODIFIED Requirements

### Requirement: Hollowing performance
On the reference machine slicing the 1 M triangle, 50 mm benchmark model hollowed with a 2 mm wall and 4 holes SHALL
take at most twice the time of slicing it solid, with at most 150 MB of extra memory, and with the default infill at
most 25 % longer than hollowed without it; the background trapped resin
check of that model SHALL finish within 1.5 s. Placing, dragging or removing a hole SHALL update the view within one
frame. A benchmark SHALL track this.

#### Scenario: Benchmark
- **WHEN** the hollowing benchmark runs on the reference machine
- **THEN** the hollowed slice with and without infill, extra memory and the coarse check are within the budget
