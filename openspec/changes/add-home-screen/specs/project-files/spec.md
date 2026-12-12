## MODIFIED Requirements

### Requirement: Project file format
The system SHALL save projects as `.rfproj` files: a ZIP container holding `project.json` and, for embedded models, the model files under `models/`. `project.json` SHALL carry a format version and SHALL describe every model on the plate (name, source, base matrix, rotation, scale, position, unit), the selected printer and resin (see "Profile snapshots"), and the camera view. It SHALL also carry a `summary` (number of models, printer and resin names, and the print time and layer count when the slice was current at save time) and the file SHALL hold a `thumbnail.png` preview of the models as placed; both are optional when reading. Slice results SHALL NOT be stored. A project written by a newer format version SHALL be refused with a message naming the version; unknown keys from the same major version SHALL be ignored.

#### Scenario: Round trip
- **WHEN** the user saves a project with three placed models and reopens it
- **THEN** the same models appear with identical placement, the same printer and resin values are selected, and the camera shows the same view

#### Scenario: Newer format
- **WHEN** the user opens a project saved by a future format version this build does not understand
- **THEN** the project is not opened and a message names the file's format version

#### Scenario: Preview and summary
- **WHEN** the user saves a sliced project with two models
- **THEN** the file holds `thumbnail.png` and `project.json` has a summary with 2 models, the printer, the resin, the print time and the layer count; a project without them still opens
