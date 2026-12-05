## MODIFIED Requirements

### Requirement: Undo and redo
Every transform action (field edit, quick rotation, gizmo drag, Center, Drop to plate, Keep on plate, Apply, Reset, unit change, accepting the inch hint) SHALL be a step of the scene history and so be undoable with `Ctrl+Z` and redoable with `Ctrl+Shift+Z` (also `Ctrl+Y` on Windows), and via *Edit → Undo/Redo*. Consecutive changes of the same field of the same model within 1 second (for example mouse-wheel steps) SHALL merge into one undo step; a gizmo drag SHALL always be one undo step, regardless of its duration.

#### Scenario: Undo a rotation
- **WHEN** the user presses "+90" on X and then `Ctrl+Z`
- **THEN** the model returns to its previous orientation and the fields show the previous values

#### Scenario: Undo Apply
- **WHEN** the user presses "Apply" and then `Ctrl+Z`
- **THEN** the rotation and scale fields show the values from before Apply and the model does not move

#### Scenario: Undo a gizmo drag
- **WHEN** the user rotates the model with the rotate gizmo and then presses `Ctrl+Z`
- **THEN** the model returns to its orientation before the drag
