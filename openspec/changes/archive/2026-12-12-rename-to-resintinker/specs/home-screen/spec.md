## MODIFIED Requirements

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
