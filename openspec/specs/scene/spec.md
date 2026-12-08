# scene Specification

## Purpose
Manages the models on the build plate: adding several models, listing and selecting them, deleting, duplicating and arranging them, with one undo history.

## Requirements
### Requirement: Several models on the plate
The system SHALL hold any number of models on the build plate at the same time. Each model SHALL have its own placement (transform and unit) and a display name taken from its file name.

#### Scenario: Two models
- **WHEN** the user opens one STL file and then another
- **THEN** both models are on the plate and both appear in the model list

### Requirement: Placement of added models
A newly added model SHALL be placed resting on the plate at a free spot: the position closest to the plate center where its footprint, enlarged by the arrange spacing, does not overlap the footprints of the models already on the plate. When no such spot exists on the plate, it SHALL be placed at the plate center.

#### Scenario: Second model does not overlap
- **WHEN** a model is on the plate center and a second, smaller model is added
- **THEN** the second model is placed next to the first one without overlapping it

#### Scenario: Plate is full
- **WHEN** there is no free spot on the plate for a new model
- **THEN** the model is placed at the plate center and the user can move or arrange it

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

### Requirement: Selection
The user SHALL be able to select models by clicking them in the viewport or in the list. A plain click SHALL select only the clicked model; Ctrl+click SHALL toggle a model in the selection; Shift+click in the list SHALL select the range from the last clicked row; Ctrl+A SHALL select all models; Esc and a click on empty space in the viewport SHALL clear the selection. A click SHALL only select when the pointer moved less than 4 pixels between press and release, so that dragging still navigates. A newly added or duplicated model SHALL become the selection.

#### Scenario: Click in the viewport
- **WHEN** the user clicks a model in the viewport without dragging
- **THEN** that model becomes the only selected model and is highlighted in the viewport and in the list

#### Scenario: Drag does not select
- **WHEN** the user drags with the orbit button starting on a model
- **THEN** the view orbits and the selection does not change

#### Scenario: Multiple selection
- **WHEN** the user Ctrl+clicks a second model
- **THEN** both models are selected

#### Scenario: Clear selection
- **WHEN** the user clicks empty space in the viewport or presses Esc
- **THEN** no model is selected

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

### Requirement: Duplicate models
The system SHALL duplicate the selected models with `Ctrl+D` or *Edit → Duplicate*. A copy SHALL have the same orientation, scale and unit as its original, SHALL be placed at a free spot like a newly added model, and SHALL share the original's mesh data instead of copying it.

#### Scenario: Duplicate a model
- **WHEN** one model is selected and the user presses `Ctrl+D`
- **THEN** a second, identically oriented and scaled copy appears next to it, is selected, and memory use grows by much less than the model's mesh size

### Requirement: Arrange
The "Move" section of the Transform panel SHALL provide an "Arrange" button and a spacing field next to it (the arrange spacing from Preferences; editing it there changes and saves that preference). "Arrange" SHALL be available whenever models are on the plate, regardless of the selection, and SHALL lay out all models on the plate in rows, ordered by decreasing footprint depth, keeping the configured spacing between footprints and between footprints and the plate edge, without changing orientation or scale. The arrangement SHALL be centered on the plate. Models that do not fit SHALL be placed in further rows beyond the plate (and so be marked as outside the build volume).

#### Scenario: Arrange without a selection
- **WHEN** two models are on the plate and none is selected
- **THEN** "Arrange" and its spacing field in the Move section are enabled

#### Scenario: Arrange several models
- **WHEN** four small models overlap at the plate center and the user presses "Arrange"
- **THEN** the models are placed in rows on the plate with the configured spacing and none of them overlap

### Requirement: Scene history
Adding (including loading a file), deleting, duplicating, arranging and every transform action SHALL be steps of one scene-wide undo/redo history (`Ctrl+Z`, `Ctrl+Shift+Z`, `Ctrl+Y` on Windows, *Edit → Undo/Redo*). Undo and redo SHALL restore model placements exactly. Selection changes SHALL NOT be undo steps; after undo or redo, models that no longer exist are removed from the selection.

#### Scenario: Undo adding a model
- **WHEN** the user opens a file and then presses `Ctrl+Z`
- **THEN** the new model is removed from the plate and the previously present models are unchanged

#### Scenario: Undo a transform of another model
- **WHEN** the user rotates model A, selects model B and presses `Ctrl+Z`
- **THEN** model A returns to its previous orientation

### Requirement: Multi-model performance
On the reference machine, with 20 models of 1,000,000 triangles each on the plate (or duplicates of one), orbiting the view SHALL keep at least 60 frames per second, and duplicating a model SHALL complete within one frame without copying mesh data.

#### Scenario: Twenty large models
- **WHEN** 20 models of 1,000,000 triangles are on the plate and the user orbits the view on the reference machine
- **THEN** the frame rate stays at or above 60 FPS
