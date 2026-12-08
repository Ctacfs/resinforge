# support-islands Specification

## Purpose
Automatic detection of unsupported islands on the sliced model and supports, shown in the Supports mode.

## Requirements
### Requirement: Island detection
The application SHALL find islands: connected lit regions of a layer (pixels at least half lit) that do not overlap
any lit pixel of the previous layer, on a slice of all models (hollowed models with their cavities, infill, drain holes
and channels) with their valid supports and rafts at the current
printer and resin layer height. Regions of the first layer (on the plate) and regions smaller than the minimum island
size from the View block SHALL NOT count as islands. For each island
the layer, height, area and center SHALL be known.

#### Scenario: Unsupported sphere bottom
- **WHEN** a model lifted above the plate (supports with "Model lift") has no support under its lowest point
- **THEN** an island is reported at the lowest point of the model

#### Scenario: Supported
- **WHEN** a support is placed at that lowest point
- **THEN** that island is no longer reported

#### Scenario: Cavity ceiling
- **WHEN** a lifted, supported sphere is hollowed without infill
- **THEN** an island is reported at the top of its cavity (the first layer of the ceiling)

#### Scenario: Cavity ceiling with infill
- **WHEN** the same sphere is hollowed with the default infill
- **THEN** the lattice is in the checked slice and adds no islands of its own

### Requirement: Automatic check
While Islands is on in the View block and the Supports mode is active, the check SHALL run in the background about one second after the last change
of models, supports, raft/lift, printer, layer height or the minimum island size, cancel and restart on further changes, and never block the
UI. The check and the Slice mode SHALL share a slice result made with the same settings: the check SHALL not slice
again when the Slice mode's result is current, and the Slice mode SHALL show the check's slice at once when it is
current. While a check runs the panel SHALL show it; turning Islands off SHALL cancel it and hide the results. Until the
new result arrives, the last result SHALL stay visible as stale: grey markers, a dimmed list and "updating…" in the
summary. Stale markers SHALL stay attached to their model (moving, rotating and scaling with it) and SHALL disappear
when their model is removed.

#### Scenario: Re-check after a change
- **WHEN** the user places a support while Islands is on
- **THEN** about a second later the island list is updated without any action

#### Scenario: Last result while checking
- **WHEN** the user places a support while islands are shown
- **THEN** the island markers stay, drawn grey, until the new result replaces them

#### Scenario: Stale markers follow the model
- **WHEN** the user moves a model by 5 mm while its island result is stale
- **THEN** its island markers move by 5 mm with it

#### Scenario: Shared slice
- **WHEN** the island check has finished and the user switches to the Slice mode without changing anything
- **THEN** the layers and statistics are shown at once, without slicing again

### Requirement: Island markers and list
Found islands SHALL be shown as markers at their centers in the viewport (Supports mode; models in front of a marker
hide it, the list keeps every island findable) and as
a list in the Supports panel (count, then layer, height and area per island, sorted from the bottom). Clicking a row
SHALL move the orbit center to the island and bring the camera close to it.

#### Scenario: Jump to an island
- **WHEN** the user clicks an island in the list
- **THEN** the view centers on the island marker at close range

### Requirement: Island check performance
The check for a 2-million-triangle model with 1,000 supports at 0.05 mm layers (about 1,000 layers) SHALL finish
within 3 s on the reference machine; island detection alone SHALL take under 0.5 s of it.

#### Scenario: Budget
- **WHEN** the island benchmark runs
- **THEN** it reports the slice and detection times within the budget
