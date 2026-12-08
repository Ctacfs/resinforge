## MODIFIED Requirements

### Requirement: Delete models
The system SHALL delete the selected models with the Delete key, X or *Edit → Delete* (in the Supports and Hollow modes only when no support or drain hole is selected; those are removed first), delete a single model with its row's delete button, and remove all models with "Clear plate". Deleting SHALL be undoable.

#### Scenario: Delete key
- **WHEN** two models are selected and the user presses Delete
- **THEN** both models are removed from the plate and the list

#### Scenario: Undo clear plate
- **WHEN** the user presses "Clear plate" and then `Ctrl+Z`
- **THEN** all models are back with their previous placements

#### Scenario: X deletes the selected model
- **WHEN** a model is selected in the Transform mode (or in Hollow/Supports with no hole or support selected) and the user presses X
- **THEN** the model is removed, and Ctrl+Z brings it back
