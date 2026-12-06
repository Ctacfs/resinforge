## MODIFIED Requirements

### Requirement: Model list
The Plates block of the left panel SHALL show the plate as a row ("Plate 1") with all models on it listed below in
the order they were added. Each model row SHALL show the model name, a warning marker when the model is outside the
build volume, the supports marker, and a delete button. The block SHALL provide a "Clear plate" button. The list
SHALL show a hint when the plate is empty.

#### Scenario: Out-of-volume marker
- **WHEN** a model is moved partly off the plate
- **THEN** its row shows a warning marker

#### Scenario: Empty plate
- **WHEN** no model is on the plate
- **THEN** the list shows a hint on how to add models and "Clear plate" is disabled
