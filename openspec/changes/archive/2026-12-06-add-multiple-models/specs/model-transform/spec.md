## MODIFIED Requirements

### Requirement: Base state and current transform
The system SHALL keep, for each model on the plate, a base state and a current transform on top of it consisting of a rotation, a scale and a position. Rotation and scale SHALL be applied around the center of the model's bounding box, rotation around the plate axes and scale along the plate axes. After loading, the base state is the model as stored in the file (in the chosen units) and the current transform is identity rotation, 100% scale, resting on the plate at the spot chosen when it was added. The Transform panel SHALL show and edit the placement of the single selected model.

#### Scenario: Freshly loaded model
- **WHEN** a model has been loaded onto an empty plate
- **THEN** the rotation fields show 0°, the scale fields show 100%, X and Y show 0 mm and the model rests on the plate

#### Scenario: Placement per model
- **WHEN** the user rotates model A, then selects model B
- **THEN** the panel shows B's own values and A keeps its rotation

### Requirement: Model units
The Scale section SHALL let the user choose the unit the model's file coordinates are in: millimeters, centimeters or inches (factor 1, 10 or 25.4 to millimeters). Changing the unit SHALL rescale the model while keeping the percent scale. A newly loaded model SHALL use the default unit from Preferences. When a newly loaded model is smaller than 10 mm along every axis in the chosen unit, and that unit is not inches, the system SHALL show a non-modal hint naming that model and offering to switch it to inches; the hint SHALL be dismissable and SHALL disappear on its own once that model is transformed or deleted, or another model is loaded.

#### Scenario: Switch to inches
- **WHEN** the user selects "inch" for a model that is 3.7 × 2.8 × 3.3 mm in millimeters
- **THEN** the model becomes 94 × 71 × 84 mm (rounded) and the scale fields still show 100%

#### Scenario: Inch hint
- **WHEN** the user loads a model that is smaller than 10 mm along every axis with the default unit "mm"
- **THEN** a hint naming the model and offering "scale ×25.4" appears with buttons to accept or dismiss it, and the model can be used normally while it is shown

### Requirement: Undo and redo
Every transform action (field edit, quick rotation, Center, Drop to plate, Keep on plate, Apply, Reset, unit change, accepting the inch hint) SHALL be a step of the scene history and so be undoable with `Ctrl+Z` and redoable with `Ctrl+Shift+Z` (also `Ctrl+Y` on Windows), and via *Edit → Undo/Redo*. Consecutive changes of the same field of the same model within 1 second (for example mouse-wheel steps) SHALL merge into one undo step.

#### Scenario: Undo a rotation
- **WHEN** the user presses "+90" on X and then `Ctrl+Z`
- **THEN** the model returns to its previous orientation and the fields show the previous values

#### Scenario: Undo Apply
- **WHEN** the user presses "Apply" and then `Ctrl+Z`
- **THEN** the rotation and scale fields show the values from before Apply and the model does not move
