## MODIFIED Requirements

### Requirement: Scene display
The viewport SHALL display the build plate of the selected printer (initially the Anycubic Photon Mono 4K, 134.4 × 84 mm plate) and all models on the plate with their current transforms, with lighting that makes surface shape readable. Selected models SHALL be highlighted. A model that is not fully inside the build volume SHALL be tinted red (also when selected, in a lighter shade). Picking (zoom to the point under the cursor, click selection) SHALL use the transformed models. "Fit to view" SHALL frame the selected models, or all models when none is selected.

#### Scenario: Empty scene
- **WHEN** the application starts without a model
- **THEN** the build plate is shown, viewed from a default angle, with a hint on how to open a model

#### Scenario: Model loaded
- **WHEN** a model has been loaded onto an empty plate
- **THEN** it is shown centered on the build plate, resting on it, and the camera frames it

#### Scenario: Further models keep the camera
- **WHEN** a model is added while other models are on the plate
- **THEN** the camera does not move

#### Scenario: Transformed model
- **WHEN** a model has been moved, rotated or scaled
- **THEN** the viewport shows it in its new placement, and zooming with the cursor over the model zooms towards the point under the cursor on the transformed surface

#### Scenario: Selection highlight
- **WHEN** a model is selected
- **THEN** it is drawn in the highlight color while unselected models keep the normal color
