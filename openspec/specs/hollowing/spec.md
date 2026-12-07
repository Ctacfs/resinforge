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
In the Hollow mode a click on a model surface SHALL place one drain hole there: a cylinder with the panel's diameter
(default 3 mm, 1–10 mm) and depth (default wall thickness + 1 mm, 0.5–30 mm), pointing into the model along the
surface normal and starting slightly outside the surface. Placing a hole SHALL select it and its model and make it the
active hole. A click on a hole SHALL select it (Ctrl+click adds or removes; the last one is active); dragging a selected
hole SHALL slide it along the surface; a selected hole SHALL show a tail from its outer end with a handle, and dragging
the handle SHALL tilt the hole about its contact point (at most 80° from the surface normal; "Reset direction" puts the
selected holes back along the normal); X or Delete SHALL remove the selected holes; "Apply to selected" SHALL put the
panel's diameter and depth on them; Esc SHALL clear the hole selection. Holes SHALL be stored in model coordinates,
follow moves, rotations and scaling, and be drawn as semi-transparent cylinders in every mode (active and selected
holes highlighted). Every placement, drag, removal or apply SHALL be one undo step. Holes on a model without Hollow
SHALL be kept but not cut, and the panel SHALL say so. Dragging a hole SHALL keep it on the part of the surface it is
on (the surface point under the cursor nearest to the hole), so a hole on the bottom can be dragged from any view. A
support or branch whose whole contact patch falls inside a drain hole of a hollowed model SHALL NOT be placed (with a
message); a patch that touches the model anywhere SHALL be placed.

#### Scenario: Place and remove
- **WHEN** the user clicks the side of a hollowed model, then presses X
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
the hole's diameter from the point of the hole axis at the clicked point's height (clamped to the hole's length) to
the clicked point, extended slightly outside the surface. E SHALL stay active until Esc or the right button; each
channel SHALL be one undo step; X with a channel's end selected SHALL remove only that channel.

#### Scenario: Model on the plate
- **WHEN** a hollowed box stands on the plate, the user places a hole on its bottom face and adds a channel to its side
- **THEN** the sliced layers show the vertical hole from the bottom into the cavity and a horizontal channel from it to the side wall, and the trapped resin check reports no closed cavity

### Requirement: Cavity and holes in slices
Slicing SHALL hollow every model with Hollow on: a pixel inside the model SHALL be cleared when its distance in 3D
(across layers, using the layer height) to the outside of the model is larger than the wall thickness, within one
cavity grid cell (at most 0.1 mm). Drain holes and channels SHALL clear the pixels inside their cylinders in that
model's layers only. Supports, rafts and other models SHALL NOT be hollowed or cut; where they overlap a hollowed
model the union is printed. Resin volume and print time SHALL follow the hollowed layers. When holes cut away the
top of a model, the print SHALL end at the last lit layer (no empty layers at the end).

#### Scenario: Supports stay solid
- **WHEN** a hollowed model with supports is sliced
- **THEN** the supports' cross-sections are fully lit and only the model is hollow

#### Scenario: Less resin
- **WHEN** a 40 mm sphere is hollowed with a 2 mm wall
- **THEN** the reported resin volume is within 3 % of the analytic shell volume plus the remaining solid caps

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
take at most twice the time of slicing it solid, with at most 150 MB of extra memory; the background trapped resin
check of that model SHALL finish within 1.5 s. Placing, dragging or removing a hole SHALL update the view within one
frame. A benchmark SHALL track this.

#### Scenario: Benchmark
- **WHEN** the hollowing benchmark runs on the reference machine
- **THEN** the hollowed slice, extra memory and the coarse check are within the budget
