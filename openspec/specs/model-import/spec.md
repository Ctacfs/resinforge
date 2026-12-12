# model-import Specification

## Purpose
Lets users bring 3D models into ResinTinker so they can be inspected, prepared and later sliced for printing.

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
The system SHALL let the user add models through an "Open" action (File menu, the Home screen and the standard keyboard shortcut), which accepts several files at once, by dragging one or more files onto the window, and from the model cards of the Home screen. Every model file added from disk SHALL be recorded in the recent models list with the time. Opened models SHALL be added to the plate; models already on the plate SHALL stay. A project file (`.rtproj`, or `.rfproj` from ResinForge) chosen through Open or dropped onto the window SHALL open as a project (replacing the current scene after the unsaved-changes prompt) instead of being added.

#### Scenario: Open via dialog
- **WHEN** the user triggers "Open" and selects an STL file
- **THEN** the model is loaded and added to the plate next to the models already there

#### Scenario: Several files
- **WHEN** the user selects three STL files in the Open dialog or drops them onto the window
- **THEN** all three models are loaded in the background and added to the plate

#### Scenario: Drag and drop
- **WHEN** the user drops an STL file onto the window
- **THEN** the model is loaded and added to the plate

#### Scenario: Project file
- **WHEN** the user drops a `.rtproj` file onto the window
- **THEN** the project opens in place of the current scene (after asking about unsaved changes)

#### Scenario: Remembered model
- **WHEN** the user opens `leaf_mug.stl` through Open
- **THEN** it is first in the Home screen's models column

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
The system SHALL reject unreadable, truncated or malformed files with a clear, non-modal error message and SHALL leave the models on the plate unchanged; other files opened together with it SHALL still be added.

#### Scenario: Truncated binary STL
- **WHEN** the user opens a binary STL whose size does not match its declared triangle count
- **THEN** an error message names the file and the problem, and the models on the plate stay as they were

#### Scenario: Not an STL
- **WHEN** the user opens a file that is not an STL
- **THEN** an error message is shown and the application keeps working

#### Scenario: One bad file among several
- **WHEN** the user opens two valid STL files and one invalid file together
- **THEN** the two valid models are added and an error names the invalid file
