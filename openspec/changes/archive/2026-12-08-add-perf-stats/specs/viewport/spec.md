## MODIFIED Requirements

### Requirement: Performance overlay
The viewport SHALL provide a toggleable overlay showing frame time, FPS, triangle count, the last model load time, the last slice (time and layers), the app's resident memory, its CPU time and CPU load, and the GPU time of a frame with the GPU load when the graphics API reports it ("—" otherwise); it SHALL be hidden by default, and the process numbers SHALL be sampled only while it is shown.

#### Scenario: Toggle overlay
- **WHEN** the user presses the overlay shortcut (F12)
- **THEN** the overlay appears, and pressing it again hides it

#### Scenario: Process numbers
- **WHEN** the overlay is shown after slicing a model
- **THEN** it shows the slice time and layer count, the app's memory in MB and its CPU load, updated every second
