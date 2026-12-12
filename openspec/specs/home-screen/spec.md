# home-screen Specification

## Purpose
The Home screen: actions, recent projects and model files as cards with previews and details.

## Requirements
### Requirement: Home screen
The system SHALL provide a Home screen filling the window below the mode bar, with three columns from left to right: actions, recent projects and recent models. The actions SHALL be New project, Open…, Back to the plate (only while the plate has models), Printers…, Preferences… and About. The Home screen SHALL be shown on start when no file is given on the command line, and SHALL open from the Home button of the mode bar. While it is shown the viewport and the side panels SHALL be hidden and kept as they were; choosing a mode SHALL leave it.

#### Scenario: Start without a file
- **WHEN** the user starts ResinTinker without arguments
- **THEN** the Home screen is shown with the recent projects and models

#### Scenario: Start with a file
- **WHEN** the user starts ResinTinker with `leaf_mug.stl`
- **THEN** the model is loaded and the Transform mode is shown, not the Home screen

#### Scenario: Back to the plate
- **WHEN** models are on the plate and the user opens Home and clicks "Back to the plate"
- **THEN** the previous mode is shown with the plate, camera and selection unchanged and no model data uploaded again

### Requirement: Recent project and model cards
The projects column SHALL show up to 30 recently used projects (opened or saved in ResinTinker) and the models column up to 30 recently used model files (added to the plate from a file, not through a project), each most recently used first, as cards with a preview and the file name below. Clicking a project card SHALL open the project (asking about unsaved changes); clicking a model card SHALL add the model to the plate and show the Transform mode. Right-clicking a card SHALL offer Open, Show in folder and Remove from list; Remove from list SHALL NOT touch the file. A card whose file no longer exists SHALL be greyed and say "File not found", and clicking it SHALL offer to remove it from the list.

#### Scenario: Open a recent model
- **WHEN** the user clicks the `leaf_mug.stl` card
- **THEN** the mug is added to the plate, the Transform mode is shown, and the card moves to the first place

#### Scenario: Missing file
- **WHEN** a recent project was deleted on disk
- **THEN** its card is greyed with "File not found", and Remove from list takes it out of the list

### Requirement: Card details
Hovering a card SHALL show its details over the card, without animation. Project details SHALL be the full path, last used, last modified, file size, number of models, printer and resin, and — when the project was saved with a current slice — print time and layer count, plus the number of missing linked models when there are any. Model details SHALL be the full path, last used, last modified, file size, triangle count and size in millimeters (X × Y × Z).

#### Scenario: Project details
- **WHEN** the user hovers the card of a project saved after slicing
- **THEN** the overlay shows its path, times, size, "3 models", the printer and resin names, and the print time and layers

#### Scenario: Model details
- **WHEN** the user hovers the `leaf_mug.stl` card
- **THEN** the overlay shows its path, times, file size, triangle count and its size in mm

### Requirement: Previews
Previews SHALL be rendered on the CPU in the background, from the default camera direction with the viewport's model colour: for models from the file, cached in the user cache folder together with the model details and renewed when the file's size or modification time changes; for projects from the image stored in the project file (a placeholder for projects without one). The Home screen SHALL show cached previews at once and placeholders until missing ones are rendered; rendering SHALL NOT block the UI. A preview of a 1 M triangle model SHALL render in at most 150 ms on the reference machine (model loading not included).

#### Scenario: First and second visit
- **WHEN** the Home screen shows a model card for the first time
- **THEN** a placeholder is shown, the preview appears when rendered, and on the next start it is shown at once from the cache

#### Scenario: Changed model file
- **WHEN** a model file in the list is overwritten by another program
- **THEN** its preview and details are rendered again
