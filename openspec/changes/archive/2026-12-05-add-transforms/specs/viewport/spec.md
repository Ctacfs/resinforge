## MODIFIED Requirements

### Requirement: Scene display
The viewport SHALL display the build plate of the selected printer (initially the Anycubic Photon Mono 4K, 134.4 × 84 mm plate) and the loaded model with its current transform, with lighting that makes surface shape readable. A model that is not fully inside the build volume SHALL be tinted red. Picking (zoom to the point under the cursor) and "fit to view" SHALL use the transformed model.

#### Scenario: Empty scene
- **WHEN** the application starts without a model
- **THEN** the build plate is shown, viewed from a default angle, with a hint on how to open a model

#### Scenario: Model loaded
- **WHEN** a model has been loaded
- **THEN** it is shown centered on the build plate, resting on it, and the camera frames it

#### Scenario: Transformed model
- **WHEN** the model has been moved, rotated or scaled
- **THEN** the viewport shows it in its new placement, and zooming with the cursor over the model zooms towards the point under the cursor on the transformed surface
