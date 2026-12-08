# hollowing Specification

## Purpose
Hollow mode: hollowing models with a wall of set thickness, drain holes and channels, the cavity in slices, and the trapped resin check.

## Requirements
### Requirement: Hollow settings
Every model SHALL have a Hollow switch (off by default) and a wall thickness (default 2 mm, 0.5–10 mm, step 0.1). The
Hollow panel SHALL edit the selected model (one model selected, or the only model on the plate) and show
"Select a single model" otherwise. Changes SHALL be undoable (one step per edit) and SHALL mark the slice outdated;
the model list SHALL mark hollowed models.

#### Scenario: Hollow a model
- **WHEN** the user turns Hollow on for the selected model with a 2 mm wall and slices
- **THEN** a layer through the middle of the model shows a 2 mm ring instead of a filled area, and Ctrl+Z makes it solid again

#### Scenario: Floor and ceiling
- **WHEN** a hollowed sphere is sliced
- **THEN** the lowest and highest 2 mm of the sphere (along the wall normal) stay solid; the cavity is closed at the top and bottom

### Requirement: Drain holes
The Hollow mode SHALL have two mouse tools: Select (the default, also every time the mode is entered) and Add hole,
switched by an "Add hole" toggle button in the Drain holes section and by the H key (the button's tooltip names it);
Esc SHALL leave Add hole. With Select, a click on a model SHALL select that model and clear the hole selection without
placing a hole, and a click on empty space SHALL clear the hole and model selection. With Add hole, a click on a model
surface SHALL place one drain hole there, and the tool SHALL stay on for further holes; while it is on, a
semi-transparent preview of the hole SHALL follow the cursor over the model surface; a drain hole is: a cylinder with the panel's diameter
(default 3 mm, 1–10 mm), pointing into the model along the surface normal and starting slightly outside the surface,
with a depth mode: Manual (the panel's depth, default wall thickness + 1 mm, 0.5–30 mm) or Through (the depth at which
any point of the hole's bottom disc first touches the next surface inside the model — the inner wall of a cavity in
the mesh or the cavity made by Hollow — plus the panel's offset, −10…+10 mm, default 0; clamped to 0.5–30 mm; if no
surface is found within 30 mm the hole is 30 mm deep and the panel says so). A Through hole SHALL update its depth when
it is moved or tilted, when the wall changes and when the model is scaled, and the Add hole preview SHALL show that
depth. Placing a hole SHALL select it and its model and make it the
active hole. A click on a hole SHALL select it (Ctrl+click adds or removes; the last one is active); dragging a selected
hole SHALL slide it along the surface; a selected hole SHALL show a tail from its outer end with a handle, and dragging
the handle SHALL tilt the hole about its contact point (at most 80° from the surface normal; "Reset direction" puts the
selected holes back along the normal); X or Delete SHALL remove the selected holes; the panel SHALL show the active hole's
diameter, depth mode, depth and offset, and a change of one of them SHALL apply to the selected holes at once (that
value only; with no hole selected it is used for new holes); in the "Hole depth" subsection Manual SHALL show the
Depth field and Through the Offset field with a slider (−10…+10 mm, 0 in the middle) kept in sync with it, and a
slider drag SHALL update the holes live and be one undo step; Esc SHALL stop a drag, then E, then the Add hole tool, then clear the hole selection. Holes SHALL be stored in model coordinates,
follow moves, rotations and scaling, and be drawn as semi-transparent cylinders in every mode (active and selected
holes highlighted). Every placement, drag, removal or value change SHALL be one undo step. Holes SHALL be cut on every model,
with or without Hollow. Dragging a hole SHALL keep it on the part of the surface it is
on (the surface point under the cursor nearest to the hole), so a hole on the bottom can be dragged from any view. A
support or branch whose whole contact patch falls inside a drain hole SHALL NOT be placed (with a
message); a patch that touches the model anywhere SHALL be placed.

#### Scenario: Select without a hole
- **WHEN** the Hollow mode is entered and the user clicks a model
- **THEN** the model is selected, no hole is added and nothing is put on the undo stack

#### Scenario: Add hole tool
- **WHEN** the user presses H and clicks a model twice, then presses Esc and clicks the model again
- **THEN** two holes are placed (each one undo step), and the last click only selects the model

#### Scenario: Place and remove
- **WHEN** with Add hole on, the user clicks the side of a hollowed model, then presses X
- **THEN** a 3 mm hole appears at the click pointing inward and is selected; X removes it; Ctrl+Z brings it back

#### Scenario: Tilt a hole
- **WHEN** the user drags the handle of a selected hole sideways
- **THEN** the hole turns about its contact point toward the handle, stops at 80° from the surface normal, and the
  tilt is one undo step

#### Scenario: Holes follow the model
- **WHEN** a model with two holes is rotated 90° about X
- **THEN** both holes stay on the same model points with their axes rotated

#### Scenario: Values apply at once
- **WHEN** a Through hole is selected and the user drags the offset slider from 0 to +2 mm and releases it
- **THEN** the hole's depth follows the slider while dragging, the Offset field shows 2.0, and one Ctrl+Z returns
  the hole to offset 0

#### Scenario: Through hole reaches the cavity
- **WHEN** with Through selected, the user places a hole on a hollowed sphere with a 2 mm wall
- **THEN** the hole is about 2 mm deep (its bottom touches the cavity), and with an offset of +1 mm about 3 mm

#### Scenario: Tilted through hole
- **WHEN** a Through hole is tilted 30° on a box with a cavity in its mesh
- **THEN** its depth shrinks so that the first point of its bottom disc touches the inner wall

#### Scenario: Cavity in the STL
- **WHEN** a model without Hollow whose mesh has an inner cavity gets a Through hole and is sliced
- **THEN** the hole is cut through the outer wall into the cavity in the layers

### Requirement: Drain channels
With an active hole, E followed by a click on a model surface SHALL add a channel to that hole: a straight cylinder of
the hole's diameter from the hole's contact point (the center of its mouth on the surface) to the clicked point,
extended slightly outside the surface. While E is on, a semi-transparent preview of the channel SHALL run from the
contact point toward the cursor (to the surface point under it, or along the view ray when the cursor is off the
model); a click on the model adds the previewed channel. E SHALL stay active until Esc or the right button; each
channel SHALL be one undo step; X with a channel's end selected SHALL remove only that channel.

#### Scenario: Model on the plate
- **WHEN** a hollowed box stands on the plate, the user places a hole on its bottom face and adds a channel to its side
- **THEN** the sliced layers show the vertical hole from the bottom into the cavity and a channel from the hole's mouth to the side wall, and the trapped resin check reports no closed cavity

#### Scenario: Channel preview
- **WHEN** E is on and the cursor moves over the model
- **THEN** a semi-transparent channel runs from the active hole's mouth to the point under the cursor, and a click adds exactly that channel

### Requirement: Cavity and holes in slices
Slicing SHALL hollow every model with Hollow on: a pixel inside the model SHALL be cleared when its distance in 3D
(across layers, using the layer height) to the outside of the model is larger than the wall thickness, within one
cavity grid cell (at most 0.1 mm). Drain holes and channels SHALL clear the pixels inside their cylinders in that
model's layers only, on every model with holes (with Hollow off only the holes are cut). Supports, rafts and other models SHALL NOT be hollowed or cut; where they overlap a hollowed
model the union is printed. Resin volume and print time SHALL follow the hollowed layers. When holes cut away the
top of a model, the print SHALL end at the last lit layer (no empty layers at the end).

#### Scenario: Supports stay solid
- **WHEN** a hollowed model with supports is sliced
- **THEN** the supports' cross-sections are fully lit and only the model is hollow

#### Scenario: Less resin
- **WHEN** a 40 mm sphere is hollowed with a 2 mm wall
- **THEN** the reported resin volume is within 3 % of the analytic shell volume plus the remaining solid caps

#### Scenario: Holes without Hollow
- **WHEN** a solid model with Hollow off has a 3 mm Manual hole 5 mm deep on its side and is sliced
- **THEN** the layers at the hole's height are dark inside the hole's cylinder and the rest of the model is solid

### Requirement: Trapped resin check
The application SHALL find closed cavities: empty regions inside hollowed models with no path to the outside through
the layers (holes and channels open such paths; below the first layer the plate counts as closed for a model standing
on it and as open for a lifted model). Cavities smaller than 1 mm³ SHALL be ignored. While "Trapped resin" is on in
the View block and the Hollow mode is active, the check SHALL run in the background on a coarse slice about one
second after the last change, cancel and restart on further changes, use at most half of the hardware threads (navigation, including the
SpaceMouse, keeps its frame rate) and never block the UI; the Hollow panel SHALL
list closed cavities (model, volume) and a click on one SHALL frame it. Every real slice SHALL run the check and the
Slice panel SHALL show the number of closed cavities as a warning (export stays possible). Until a new result
arrives, the last one SHALL stay visible as stale (grey markers, a dimmed list, "updating…"); stale markers SHALL stay
attached to their model and SHALL disappear when the model is removed or its Hollow is turned off.

#### Scenario: No hole
- **WHEN** a lifted model is hollowed without holes
- **THEN** within about two seconds the Hollow panel lists one closed cavity

#### Scenario: Hole added
- **WHEN** a hole reaching the cavity is placed
- **THEN** the closed cavity disappears from the list

#### Scenario: Last result while checking
- **WHEN** a hole is placed while a closed cavity is shown
- **THEN** the cavity marker stays, drawn grey, until the new result removes it

### Requirement: Hollowing performance
On the reference machine slicing the 1 M triangle, 50 mm benchmark model hollowed with a 2 mm wall and 4 holes SHALL
take at most twice the time of slicing it solid, with at most 150 MB of extra memory, and with the default infill at
most 25 % longer than hollowed without it; the background trapped resin
check of that model SHALL finish within 1.5 s. Placing, dragging or removing a hole SHALL update the view within one
frame. A benchmark SHALL track this.

#### Scenario: Benchmark
- **WHEN** the hollowing benchmark runs on the reference machine
- **THEN** the hollowed slice with and without infill, extra memory and the coarse check are within the budget

### Requirement: Infill settings
Every model SHALL have infill settings: an Infill switch (off by default), a cell size (default 8 mm, 3–30 mm, step
0.5), a strut diameter (default 1.2 mm, 0.5–5 mm, step 0.1) and a Cross braces switch (on by default). The Hollow
panel SHALL show them in an Infill section for the selected model while its Hollow switch is on, with an estimate of
the share of the cavity volume the lattice fills. Changes SHALL be undoable (one step per edit) and SHALL mark the
slice outdated. Turning Hollow off SHALL keep the infill settings; they apply again when Hollow is turned on.

#### Scenario: Turn infill on
- **WHEN** the user turns Infill on for a hollowed model with the default values
- **THEN** the panel shows 8 mm, 1.2 mm, Cross braces on and an estimate of about 12 %, and Ctrl+Z turns it off again

#### Scenario: Pillars only
- **WHEN** the user turns Cross braces off
- **THEN** the estimate drops to about 2 %

### Requirement: Infill in slices
Slicing SHALL fill the cavity of every hollowed model with Infill on with a lattice: vertical pillars of the strut
diameter on a square grid with the cell size, aligned with the plate X and Y axes and anchored to the center of the
model's bounds (moving the model moves the lattice with it), and, with Cross braces on, struts at 45° in the vertical
planes through neighbouring pillars, crossing between nodes one cell apart horizontally and vertically. The lattice
SHALL be lit only inside the cavity and SHALL join the wall. Drain holes and channels SHALL cut through the lattice.
A lattice pixel SHALL be kept only when it is supported from below by the wall or by kept lattice (within one cavity
grid cell), so the lattice never creates islands; pieces left hanging (for example above a hole that cut a pillar)
SHALL be dropped. The island check, the trapped resin check, resin volume and print time SHALL include the lattice.

#### Scenario: Pillars in a layer
- **WHEN** a hollowed 40 mm cube with the default infill is sliced
- **THEN** a layer through its middle shows the wall ring plus pillar dots 8 mm apart of about 1.2 mm diameter and
  brace sections, and the lit area of the cavity is within 3 % of the analytic lattice area at that height

#### Scenario: No islands from the lattice
- **WHEN** a lifted, supported, hollowed sphere with infill and a drain hole on its bottom is checked for islands
- **THEN** no island is reported inside the cavity apart from those reported for the same model without infill

#### Scenario: Holes cut the lattice
- **WHEN** a drain hole's cylinder crosses a pillar
- **THEN** the pixels inside the hole cylinder are dark in every layer and the trapped resin check still finds the
  cavity open
