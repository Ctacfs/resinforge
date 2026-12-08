## MODIFIED Requirements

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
