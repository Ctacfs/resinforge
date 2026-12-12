## MODIFIED Requirements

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
