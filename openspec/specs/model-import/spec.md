# model-import Specification

## Purpose
Lets users bring 3D models into ResinForge so they can be inspected, prepared and later sliced for printing.

## Requirements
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

### Requirement: Ways to open a model
The system SHALL let the user open a model through an "Open" action (menu/toolbar and the standard keyboard shortcut) and by dragging a file onto the window.

#### Scenario: Open via dialog
- **WHEN** the user triggers "Open" and selects an STL file
- **THEN** the model is loaded and replaces the currently shown model

#### Scenario: Drag and drop
- **WHEN** the user drops an STL file onto the window
- **THEN** the model is loaded and replaces the currently shown model

### Requirement: Non-blocking loading
Model loading SHALL NOT block the user interface; the viewport keeps rendering and responding to navigation while a file is loading, and the user sees that loading is in progress.

#### Scenario: Large file
- **WHEN** the user opens a large STL file
- **THEN** a loading indicator is shown and the current view remains navigable until the new model appears

### Requirement: Load performance
On the reference machine, a binary STL with 1,000,000 triangles SHALL be loaded and displayed within 1 second of the user confirming the file.

#### Scenario: One million triangles
- **WHEN** the user opens a 1,000,000-triangle binary STL on the reference machine
- **THEN** the model is displayed within 1 second and the measured load time is shown in the performance overlay

### Requirement: Invalid files
The system SHALL reject unreadable, truncated or malformed files with a clear, non-modal error message and SHALL keep the previously shown model.

#### Scenario: Truncated binary STL
- **WHEN** the user opens a binary STL whose size does not match its declared triangle count
- **THEN** an error message names the file and the problem, and the previous model stays visible

#### Scenario: Not an STL
- **WHEN** the user opens a file that is not an STL
- **THEN** an error message is shown and the application keeps working
