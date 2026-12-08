## MODIFIED Requirements

### Requirement: Delete models
The system SHALL delete the selected models with the Delete key or *Edit → Delete* (in the Supports and Hollow modes these remove the selected supports or drain holes instead, never models) and, in the Transform mode only, with X, delete a single model with its row's delete button, and remove all models with "Clear plate". Deleting SHALL be undoable.

#### Scenario: Delete key
- **WHEN** two models are selected and the user presses Delete
- **THEN** both models are removed from the plate and the list

#### Scenario: Undo clear plate
- **WHEN** the user presses "Clear plate" and then `Ctrl+Z`
- **THEN** all models are back with their previous placements

#### Scenario: X deletes the selected model
- **WHEN** a model is selected in the Transform mode and the user presses X
- **THEN** the model is removed, and Ctrl+Z brings it back

#### Scenario: X does not delete models in other modes
- **WHEN** a model is selected in the Hollow or Supports mode with no drain hole or support selected and the user presses X
- **THEN** nothing is removed
