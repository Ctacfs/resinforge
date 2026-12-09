# export-checks Specification

## Purpose
Checks of the slice result and the scene shown before export in the Slice mode, with navigation to where each problem is fixed.

## Requirements

### Requirement: Checks section
The Slice panel SHALL show a *Checks* section above *Export…* while a slice result exists. It SHALL list, in this
order, each with ✓ when clean or ⚠ with a count: models outside the build volume (parts outside are cut), unsupported
islands (detected on the current slice with the minimum island size from the View block), closed cavities in
hollowed models, invalid supports (not sliced) and steep supports. The list SHALL follow the current result and scene:
it SHALL update when a new result arrives or when models, supports or the minimum island size change, and while the
result is outdated or being made it SHALL show the last values dimmed. A click on a warning SHALL switch to the mode
where it is fixed and point at the first problem: Transform with the first model outside the volume selected; Supports
with the first island framed; Hollow with the first closed cavity framed; Supports with the invalid or steep supports
selected.

#### Scenario: Clean model
- **WHEN** a model on the plate with supports holding every island is sliced
- **THEN** every check shows ✓

#### Scenario: Unsupported island
- **WHEN** the asymmetric sphere is lifted without supports and sliced
- **THEN** the islands check shows ⚠ with at least one island, and a click on it switches to the Supports mode and
  frames the lowest island

#### Scenario: Model outside the volume
- **WHEN** a model is moved partly beyond the plate edge and sliced
- **THEN** the volume check shows ⚠ 1, and a click on it switches to the Transform mode with that model selected

#### Scenario: Minimum size change
- **WHEN** the user raises the minimum island size in the View block after slicing
- **THEN** the islands count updates without slicing again

### Requirement: Islands on every slice
Every real slice SHALL detect islands in the background as part of the slicing job, before the result is shown, using
the minimum island size from the View block. The Supports mode's automatic check SHALL adopt these islands together
with the slice when the slice is current, and the Slice mode SHALL adopt the check's islands with its slice. Island
detection SHALL add at most 0.5 s to the slicing of a 2-million-triangle model at 0.05 mm layers on the reference
machine.

#### Scenario: Shared both ways
- **WHEN** the user slices in the Slice mode and switches to Supports with Islands on
- **THEN** the islands are shown at once, without another slice or detection
