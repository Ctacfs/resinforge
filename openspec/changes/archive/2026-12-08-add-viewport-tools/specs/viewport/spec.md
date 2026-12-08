## ADDED Requirements

### Requirement: Layer range slider
The viewport SHALL show a vertical slider with two handles (bottom and top) on its left edge, right of the left panel,
in every mode while the plate has models. Its scale SHALL be layers of the Slice resin's layer height, from 0 to the top
of the highest object (models and supports); labels next to the handles SHALL show the layer number and its height in
mm. Everything above the top handle and below the bottom handle SHALL be cut away in the view (models, supports,
drain holes and previews; not the plate, its grid and outline, or the raft), and the faces cut open SHALL be filled
with a solid cap color (semi-transparent models: a semi-transparent cap). The wheel over the slider SHALL move the nearer handle by one layer; double-click on a handle
SHALL move it back to its end. A layer height change SHALL keep the handles at the same height. Clicks, hover previews,
double-click orbit centers and zoom to cursor SHALL pass through the cut-away parts. The slider SHALL affect only the
view: slicing, export, the build volume check and project files SHALL NOT change, and the handles SHALL start at the
ends when a file is opened. Navigation with the clip active SHALL keep the rendering performance requirement.

#### Scenario: Cut the top off
- **WHEN** the user drags the top handle of a hollowed sphere down to its middle layer
- **THEN** the upper half disappears, the cut ring is drawn in the cap color, and the label shows that layer's number
  and height

#### Scenario: Supports through the cut
- **WHEN** the top handle hides the upper half of a model and the user clicks in the Supports mode where the hidden
  part was
- **THEN** the support goes on the visible surface behind the click, not on the hidden part

#### Scenario: View only
- **WHEN** the clip is active and the user slices and exports
- **THEN** the layers are complete and the slice result is not outdated by moving the handles

### Requirement: Section under the cursor
While the Section under the cursor switch is on, in every mode, while the cursor is over a model and no drag (gizmo,
hole, support, handle or navigation) is in progress, the viewport SHALL draw
the outline of the section of all models at the height of the point under the cursor (sampled at the middle of that
layer, as the slicer does), on top of the models, with a label next to the cursor: the section area in mm², the layer
number and its height. The outline SHALL be recomputed in the background when the cursor moves to another layer,
without blocking the interface, and SHALL show within 50 ms for a 2,000,000-triangle model on the reference machine.
A switch in the View block SHALL turn it off.

#### Scenario: Area of a cylinder section
- **WHEN** the cursor is over the side of a vertical cylinder of 10 mm radius in the Supports mode
- **THEN** a circle outline is drawn at that height and the label shows about 314 mm² (within 1 %)

#### Scenario: Hollow section
- **WHEN** the cursor is over a model whose mesh has an inner cavity
- **THEN** both the outer and the inner outline are drawn and the area is the outer minus the inner area

### Requirement: View cube
The viewport SHALL show a view cube at its top left, right of the left panel, that turns with the camera. Its faces
SHALL be labeled Top, Bottom, Front, Back, Left and Right, with the X, Y and Z axes in red, green and blue. A click on a
face SHALL turn the camera to look at that side, a click on an edge or a corner to the view between the adjoining
faces; the turn SHALL be animated (about 0.3 s) around the current orbit center, keeping the distance. Top SHALL look
straight down with +Y up on the screen.

#### Scenario: Snap to the front
- **WHEN** the user clicks the Front face of the cube
- **THEN** the camera turns to look along +Y at the orbit center, and the cube shows Front facing the user

#### Scenario: Corner view
- **WHEN** the user clicks the corner between Top, Front and Right
- **THEN** the camera looks from that corner toward the orbit center
