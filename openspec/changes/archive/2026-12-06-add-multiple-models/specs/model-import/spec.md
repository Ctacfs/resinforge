## MODIFIED Requirements

### Requirement: Ways to open a model
The system SHALL let the user add models through an "Open" action (menu/toolbar and the standard keyboard shortcut), which accepts several files at once, and by dragging one or more files onto the window. Opened models SHALL be added to the plate; models already on the plate SHALL stay.

#### Scenario: Open via dialog
- **WHEN** the user triggers "Open" and selects an STL file
- **THEN** the model is loaded and added to the plate next to the models already there

#### Scenario: Several files
- **WHEN** the user selects three STL files in the Open dialog or drops them onto the window
- **THEN** all three models are loaded in the background and added to the plate

#### Scenario: Drag and drop
- **WHEN** the user drops an STL file onto the window
- **THEN** the model is loaded and added to the plate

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
