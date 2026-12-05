## MODIFIED Requirements

### Requirement: STL import
The system SHALL load triangle meshes from STL files in both binary and ASCII encodings. STL files carry no unit; file coordinates SHALL be interpreted in the default model unit from Preferences (millimeters unless changed), and the user can change the unit of a loaded model in the Transform panel.

#### Scenario: Binary STL
- **WHEN** the user opens a valid binary STL file
- **THEN** the model appears in the viewport with the same triangle count as stored in the file

#### Scenario: ASCII STL
- **WHEN** the user opens a valid ASCII STL file
- **THEN** the model appears in the viewport with the same geometry as the equivalent binary file

#### Scenario: Binary file starting with "solid"
- **WHEN** the user opens a binary STL whose header begins with the text "solid"
- **THEN** the file is still recognized and loaded as binary

#### Scenario: Default unit
- **WHEN** the default model unit in Preferences is "inch" and the user opens an STL whose bounding box is 1 × 1 × 1 in file coordinates
- **THEN** the model is shown as 25.4 × 25.4 × 25.4 mm
