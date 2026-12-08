## MODIFIED Requirements

### Requirement: Layer range slider
The viewport SHALL show a vertical slider with two handles (bottom and top) on its right edge, left of the common panel, below the view cube,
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

#### Scenario: Layer preview
- **WHEN** the layer preview is shown in the Slice mode
- **THEN** the slider in the same place has a single handle over the sliced layers for the previewed layer, and the
  3D view's range comes back unchanged when the 3D view is shown again
