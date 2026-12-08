## MODIFIED Requirements

### Requirement: Drain holes
The Hollow mode SHALL have two mouse tools: Select (the default, also every time the mode is entered) and Add hole,
switched by an "Add hole" toggle button in the Drain holes section and by the H key (the button's tooltip names it);
Esc SHALL leave Add hole. With Select, a click on a model SHALL select that model and clear the hole selection without
placing a hole, and a click on empty space SHALL clear the hole and model selection. With Add hole, a click on a model
surface SHALL place one drain hole there, and the tool SHALL stay on for further holes; while it is on, a
semi-transparent preview of the hole SHALL follow the cursor over the model surface; a drain hole is: a cylinder with the panel's diameter
(default 3 mm, 1–10 mm) and depth (default wall thickness + 1 mm, 0.5–30 mm), pointing into the model along the
surface normal and starting slightly outside the surface. Placing a hole SHALL select it and its model and make it the
active hole. A click on a hole SHALL select it (Ctrl+click adds or removes; the last one is active); dragging a selected
hole SHALL slide it along the surface; a selected hole SHALL show a tail from its outer end with a handle, and dragging
the handle SHALL tilt the hole about its contact point (at most 80° from the surface normal; "Reset direction" puts the
selected holes back along the normal); X or Delete SHALL remove the selected holes; "Apply to selected" SHALL put the
panel's diameter and depth on them; Esc SHALL stop a drag, then E, then the Add hole tool, then clear the hole selection. Holes SHALL be stored in model coordinates,
follow moves, rotations and scaling, and be drawn as semi-transparent cylinders in every mode (active and selected
holes highlighted). Every placement, drag, removal or apply SHALL be one undo step. Holes on a model without Hollow
SHALL be kept but not cut, and the panel SHALL say so. Dragging a hole SHALL keep it on the part of the surface it is
on (the surface point under the cursor nearest to the hole), so a hole on the bottom can be dragged from any view. A
support or branch whose whole contact patch falls inside a drain hole of a hollowed model SHALL NOT be placed (with a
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
