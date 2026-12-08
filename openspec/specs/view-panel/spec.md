# view-panel Specification

## Purpose
Left panel View block: per-category visibility and transparency of models, plate, raft and support parts, view commands and SpaceMouse status; display only.

## Requirements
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
switch (the section outline and area at the hovered height, in every mode; on by default), the Fit and Reset view commands and the SpaceMouse status.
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

### Requirement: Display only
Visibility and transparency SHALL affect only the viewport. Slicing, export, the build volume check, project files
and the slice result SHALL NOT change when a category is hidden or semi-transparent.

#### Scenario: Slicing with hidden supports
- **WHEN** support stems and tips are hidden and the user slices
- **THEN** the layers contain the supports as usual and the slice result is not outdated by the view change

### Requirement: Clicks and hidden objects
Hidden categories SHALL NOT be clickable: clicks, hover previews, double-click orbit centers and zoom-to-cursor SHALL
pass through them to what is behind. In the Place tool, supports SHALL NOT catch clicks while support stems or tips
are semi-transparent or hidden: the click places a support on the model behind them, as with "Model only".
Semi-transparent supports SHALL stay selectable with the Edit tool and Ctrl+click; semi-transparent models SHALL stay
clickable. The ghost tip of the Place tool and the orbit center marker SHALL always be drawn.

#### Scenario: Placing behind hidden supports
- **WHEN** stems and tips are hidden and the user clicks where a support would cover the model
- **THEN** the click reaches the model and places a support (in Place, without "Model only")

#### Scenario: Placing through semi-transparent supports
- **WHEN** only the support tips are semi-transparent and the user clicks (Place, no Ctrl) on an existing support in front of the model
- **THEN** a new support is placed on the model and no support is selected

#### Scenario: Selecting a semi-transparent support
- **WHEN** support stems are semi-transparent and the user Ctrl+clicks a support
- **THEN** the support is selected

#### Scenario: Hidden models
- **WHEN** models are hidden
- **THEN** clicks in the viewport do not select models or place supports, and the supports and raft stay visible

### Requirement: View performance
Changing a category's state or the transparency SHALL take effect in the next frame without re-uploading model vertex
buffers or rebuilding support geometry. With semi-transparent models and supports the viewport SHALL keep the
rendering performance budget of the viewport spec.

#### Scenario: Toggle cost
- **WHEN** the user switches Models between visible and semi-transparent on a 2-million-triangle model
- **THEN** the change shows in the next frame and no vertex buffer is uploaded
