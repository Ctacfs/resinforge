# project-files Specification

## Purpose
Saving and opening ResinTinker projects (.rtproj): linked or embedded models, profile snapshots with checksum warnings, modified state, recent projects and crash recovery.

## Requirements
### Requirement: Project file format
The system SHALL save projects as `.rtproj` files: a ZIP container holding `project.json` and, for embedded models, the model files under `models/`. `project.json` SHALL carry a format version and SHALL describe every model on the plate (name, source, base matrix, rotation, scale, position, unit), the selected printer and resin (see "Profile snapshots"), and the camera view. It SHALL also carry a `summary` (number of models, printer and resin names, and the print time and layer count when the slice was current at save time) and the file SHALL hold a `thumbnail.png` preview of the models as placed; both are optional when reading. Slice results SHALL NOT be stored. A project written by a newer format version SHALL be refused with a message naming the version; unknown keys from the same major version SHALL be ignored.
`project.json` SHALL name its format `resintinker-project`. Projects saved by ResinForge (`.rfproj` files, format
`resinforge-project`) SHALL open like ResinTinker projects; saving such a project SHALL keep its file name and path,
and *Save As* SHALL suggest the `.rtproj` extension.

#### Scenario: Round trip
- **WHEN** the user saves a project with three placed models and reopens it
- **THEN** the same models appear with identical placement, the same printer and resin values are selected, and the camera shows the same view

#### Scenario: Project from ResinForge
- **WHEN** the user opens `mug.rfproj` saved by ResinForge 0.1.0-alpha.5, changes a model and saves
- **THEN** the project opens with its models, printer and resin, and the changes are written to `mug.rfproj`

#### Scenario: Newer format
- **WHEN** the user opens a project saved by a future format version this build does not understand
- **THEN** the project is not opened and a message names the file's format version

#### Scenario: Preview and summary
- **WHEN** the user saves a sliced project with two models
- **THEN** the file holds `thumbnail.png` and `project.json` has a summary with 2 models, the printer, the resin, the print time and the layer count; a project without them still opens

### Requirement: Linked and embedded models
Each model in a project SHALL be either linked or embedded. A linked model SHALL be stored as a path relative to the project file, its absolute path, the SHA-256 of the file and its size. An embedded model SHALL be stored inside the container byte for byte as the original file; models sharing a mesh (duplicates) SHALL be stored once. Models opened from files SHALL be linked by default. The user SHALL be able to switch a model between "Embed in project" and "Link to file", and "Save As Bundle…" SHALL save a copy with every model embedded so the file is self-contained.

#### Scenario: Several projects from one model
- **WHEN** the user saves two projects that use the same STL file
- **THEN** both project files only reference the STL, and each is a few kilobytes

#### Scenario: Bundle
- **WHEN** the user saves with "Save As Bundle…" and opens the result on a computer without the original STL files
- **THEN** all models load from the project file

#### Scenario: Duplicates stored once
- **WHEN** a project with five copies of one embedded model is saved
- **THEN** the container holds the model file once

### Requirement: Resolving linked models
When opening a project, a linked model SHALL be looked up first by its path relative to the project file, then by its absolute path. If the file is not found, the project SHALL still open: the model SHALL be kept as a placeholder with its placement, marked ⚠ in the model list, and the user SHALL be able to locate the file, after which it loads in place. If the file is found but its checksum differs, the model SHALL load with its stored placement and a warning that the file changed since the project was saved.

#### Scenario: Moved folder
- **WHEN** the user moves a folder containing a project and its linked STL files to another place and opens the project
- **THEN** all models load through their relative paths

#### Scenario: Missing file
- **WHEN** a linked STL file was deleted and the user opens the project
- **THEN** the project opens, the model is listed with ⚠ and a "Locate…" action, and saving keeps its entry

#### Scenario: Changed file
- **WHEN** a linked STL file was edited after the project was saved
- **THEN** the model loads with its stored placement and a warning names it as changed

### Requirement: Profile snapshots
A project SHALL store, for the printer and the resin in use: the profile id and name, a snapshot of all values used (for the resin: the effective values including unsaved edits), and a checksum of those values. When opening, if a local profile with that id exists and its checksum matches, it SHALL be selected silently (resin snapshot differences from unsaved edits are restored as unsaved edits). If the local profile is missing or its checksum differs, the user SHALL be warned, with the differing fields listed, and SHALL choose between using the project's values (resin: applied as unsaved edits on the local or a built-in profile; printer: imported as a user profile named after the project's) and keeping the local profile.

#### Scenario: Profile changed since saving
- **WHEN** the user changed the bottom exposure of their resin profile after saving a project and reopens the project
- **THEN** a warning lists "bottom exposure" with both values and offers "Use project values" and "Keep my profile"

#### Scenario: Profile missing on another computer
- **WHEN** a project made with a user printer profile is opened on a computer without that profile
- **THEN** the user is warned and can import the printer from the project, after which the plate matches the saved project

#### Scenario: Unsaved resin edits
- **WHEN** a project is saved while the resin has unsaved edits and is reopened
- **THEN** the same edits are restored as unsaved edits on that resin

### Requirement: Saving and opening
The File menu SHALL offer New project, Open…, Save, Save As…, Save As Bundle… and Recent projects (last 10). Save SHALL use Ctrl+S, Save As Ctrl+Shift+S. The window title SHALL show the project name and a marker while there are unsaved changes; placement, scene, printer and resin changes SHALL count as changes. Closing the window, New project and opening another project SHALL ask to save, discard or cancel when there are unsaved changes. Saving and opening SHALL run in the background with progress; a write SHALL be atomic, so a failed or interrupted save never damages the previous file.

#### Scenario: Unsaved marker
- **WHEN** the user moves a model in a saved project
- **THEN** the window title shows the unsaved marker until the project is saved again, and undoing back to the saved state removes it

#### Scenario: Close with changes
- **WHEN** the user closes the window with unsaved changes
- **THEN** they are asked to save, discard or cancel, and cancel keeps the application open

#### Scenario: Failed save
- **WHEN** saving fails because the disk is full
- **THEN** an error is shown and the previously saved file is unchanged

### Requirement: Crash recovery
While a scene has unsaved changes, the system SHALL save a recovery copy to the application's data directory at the configured interval (default 2 minutes) without interrupting the user (in the background, no UI freeze). Recovery copies SHALL embed models that are not linked to a file. After a clean exit the recovery copy SHALL be removed; after an unclean exit, the next start SHALL offer to restore it or discard it.

#### Scenario: Crash
- **WHEN** the application is killed 3 minutes after the last save, with changes made since
- **THEN** the next start offers to restore, and restoring brings back the scene as of the last recovery copy

#### Scenario: Clean exit
- **WHEN** the user quits normally (saving or discarding changes)
- **THEN** no restore is offered at the next start

### Requirement: Non-blocking project I/O
Saving, opening, bundling and recovery copies SHALL never block the UI thread: they run in the background with a progress indicator (for operations that take noticeable time), and the models of a project SHALL be loaded in parallel. Computing model checksums SHALL not push model loading over the model-import load budget. Absolute save and open times are bounded by the disk and are not specified.

#### Scenario: Large bundle
- **WHEN** the user saves a bundle with 500 MB of model files
- **THEN** a progress indicator is shown and the viewport stays responsive until the save completes

### Requirement: Supports in projects
Project files SHALL store the supports of every model (kind, tip points and normals in model coordinates, trunk top
positions in model coordinates, branches with their tips and node heights, the profile values they were created
with, including bracing), the plate-wide raft and lift settings (including a negative chamfer), and the "changed
after supports were placed" mark. Reopening a project SHALL restore them exactly. Supports saved before bracing
existed SHALL open without braces.

#### Scenario: Supports round trip
- **WHEN** a project with 300 supports, including bridges, dragged tips and supports with branches, is saved and reopened
- **THEN** the same supports, raft and lift are shown and slicing gives the same layers

#### Scenario: Project from before bracing
- **WHEN** a project saved before bracing existed is opened
- **THEN** its supports have no braces and slicing gives the same layers as before

### Requirement: Hollowing in projects
Project files SHALL store for every model the Hollow switch, the wall thickness and its drain holes (surface point and
normal in model coordinates, optional tilted axis, diameter, depth mode, depth, offset) with their channels (end point and normal in model coordinates), and the infill settings (switch, cell size, strut
diameter, cross braces).
Reopening a project SHALL restore them exactly; projects without these keys SHALL open with solid models and no holes, holes without a depth mode as Manual,
and projects without infill keys with Infill off
and the default values.

#### Scenario: Hollowing round trip
- **WHEN** a project with a hollowed model, three holes, a channel and infill with a 10 mm cell is saved and reopened
- **THEN** the same settings, holes, channel and infill are shown and slicing gives the same layers
