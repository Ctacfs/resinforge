## MODIFIED Requirements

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
