## MODIFIED Requirements

### Requirement: View block
The left panel SHALL contain a View block with a row per display category — Models, Plate (grid and build volume
outline), Raft, Support stems (stems, joints, bases and model-to-model ends), Support tips and Drain holes — each with a
three-state switch: visible, semi-transparent or hidden. The block SHALL provide one transparency slider (opacity
of semi-transparent categories, 10–90 %, default 35 %), an Overhangs switch with an angle (in the Supports mode,
highlight downward model faces whose slope from the horizontal is below the angle, as in PrusaSlicer's support
threshold; on by default, 45°, 10–80°), an
Islands switch (automatic island check; on by default) with the minimum island size in pixels (smaller regions are
ignored as anti-aliasing specks; default 2, 1–100), a
Trapped resin switch (automatic closed-cavity check in the Hollow mode; on by default), a Section under the cursor
switch (the section outline and area at the hovered height in the Supports and Hollow modes; on by default), the Fit and Reset view commands and the SpaceMouse status.
The settings SHALL apply immediately and persist between runs; they SHALL NOT be stored in project files.

#### Scenario: Hide the raft
- **WHEN** the user sets Raft to hidden
- **THEN** rafts are not drawn, stems and tips stay visible, and the next run starts with the raft hidden

#### Scenario: Semi-transparent model
- **WHEN** the user sets Models to semi-transparent
- **THEN** the models are drawn with the chosen opacity and the supports behind and inside them are visible through them

#### Scenario: Transparency slider
- **WHEN** the user moves the transparency slider
- **THEN** every semi-transparent category changes its opacity at once and the visible/hidden ones do not change

#### Scenario: Overhang highlight
- **WHEN** Overhangs is on with 45° in the Supports mode
- **THEN** the bottom of a sphere is tinted, its sides above the 45° line and its top are not, and no vertex buffer is uploaded

#### Scenario: Minimum island size
- **WHEN** the user raises the minimum island size from 2 to 20 pixels
- **THEN** the island check reruns and islands smaller than 20 pixels are no longer listed

#### Scenario: Overhang angle
- **WHEN** the user lowers the angle to 30°
- **THEN** a smaller part of the sphere bottom (only the flatter faces) is tinted in the next frame

#### Scenario: Turn off the trapped resin check
- **WHEN** the user turns Trapped resin off in the Hollow mode
- **THEN** a running check is cancelled, the closed cavity list is hidden, and real slices still report closed cavities in the Slice panel

#### Scenario: Section switch
- **WHEN** the user turns off Section under the cursor
- **THEN** no section outline or label is drawn while hovering a model, and the next run starts with it off
