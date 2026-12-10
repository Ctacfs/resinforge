# supports Specification

## Purpose
Manual supports: columns, model-to-model and bridge supports, Place/Edit tools, raft and lift, support profiles, behavior on transforms, history, slicing and performance.

## Requirements
### Requirement: Support types
The system SHALL offer three kinds of supports, each attached to a model:
- **column**: a tip on the model surface (contact disc penetrating the model, cone along the surface normal), a
  vertical **trunk** down to the raft ending in a widened base. The end of the tip cone and the trunk top SHALL be one
  point, stored separately from the contact point: a new column has it on the surface normal at the tip length; once
  moved, the cone runs from the contact straight to it (there is no separate connector);
- **model-to-model**: placed automatically instead of a column when the vertical path from the trunk top down is
  blocked by the same or another model; the trunk ends on the model surface below with a small tip;
- **bridge**: created by picking two points on the model; each end has a tip along its surface normal and the tips
  are joined by a straight stem.
A column or model-to-model support MAY have **branches**: extra tips, each joined by a straight branch from the end
of its tip cone to a **node** on the trunk. Trunks SHALL always be straight and vertical.
A support whose geometry cannot be built (e.g. a tip below the raft top, or a bridge whose ends are closer than their
tips) SHALL not be created, and the reason SHALL be shown.

#### Scenario: Column
- **WHEN** the user places a support under an overhang with nothing below it
- **THEN** a column from the clicked point down to the raft is created, with the trunk directly under the tip cone

#### Scenario: Blocked path
- **WHEN** the user places a support whose way down hits another part of the model
- **THEN** a model-to-model support ending on that part is created

#### Scenario: Bridge
- **WHEN** the user chooses the bridge tool and clicks two points on the model
- **THEN** a support joining the two points is created, and the first point is shown as pending until the second click (Esc cancels)

#### Scenario: Tree
- **WHEN** a column has two branches
- **THEN** it is drawn, sliced and exported as one trunk with three tips, and stands on one base

### Requirement: Place and Edit tools
The Supports mode SHALL have Place, Edit and Free edit tools; Tab SHALL cycle Place → Edit → Free edit and the
active tool SHALL be shown in the panel. In Place, a click on a model SHALL add a support of the current kind with
the current profile at the clicked surface point, and a ghost tip SHALL preview it under the cursor; the new support
SHALL become the only selected support and the active one. In Edit, a click on a support SHALL select it (making it
active). Pressing on a tip of a selected support and dragging SHALL slide only that contact point along the surface
of its model while the trunk stays (the tip cone or branch tilts; the other end of a bridge stays); pressing on the
trunk of a selected support and dragging SHALL move the trunk horizontally (with its nodes and base) while all
contact points stay. Supports are rebuilt live; drags that start elsewhere SHALL orbit/pan as usual. In all tools
Ctrl+click on a support SHALL toggle it in the selection (a support added this way becomes active), Delete or X (as
in Blender) SHALL remove the selected supports, G SHALL start moving the selected supports, E SHALL start adding
branches to the active support, Esc SHALL clear the selection. Clicks that are drags (orbit/pan) SHALL not place or
select. Models are selected through the model list in this mode.

#### Scenario: Quick selection while placing
- **WHEN** the Place tool is active and the user Ctrl+clicks a support
- **THEN** the support is selected and becomes active, and no new support is placed

#### Scenario: Switch tools
- **WHEN** the user presses Tab in the Place tool, and again
- **THEN** the Edit tool becomes active, then the Free edit tool

#### Scenario: Drag a tip
- **WHEN** a column is selected in the Edit tool and the user drags its tip 3 mm along the model
- **THEN** the contact point follows the cursor on the surface, the trunk stays where it was, the tip cone runs
  from the new contact to the trunk top, and one Ctrl+Z puts it back

#### Scenario: Drag a trunk
- **WHEN** a support with two branches is selected and the user drags its trunk 4 mm sideways
- **THEN** the trunk, its nodes and its base move 4 mm, all three contact points stay, and the tip cones and branches
  are rebuilt

#### Scenario: Cancel a drag
- **WHEN** the user presses Esc or the right button while dragging a tip or a trunk
- **THEN** the support returns to where it was and no undo step is added

### Requirement: Model-only placement
The Place tool SHALL have a "Model only" option. When enabled, clicks SHALL pass through existing supports to the model surface behind them; when disabled, a click on a support SHALL select it instead of placing.

#### Scenario: Adding among many supports
- **WHEN** "Model only" is enabled and the user clicks where an existing support covers the model
- **THEN** a new support is placed on the model surface behind it

### Requirement: Raft and lift
A model with supports SHALL be lifted above the raft by the lift height (default 5 mm), and the supports of each model SHALL stand on a raft with a height and a chamfered edge. The raft SHALL be either merged (default: the outline, convex hull, of the support bases expanded by a margin) or separate (a pad under each support base, its radius expanded by the margin). The chamfer SHALL be signed: a positive chamfer makes the raft bottom wider than its top by that amount (default 1 mm), a negative one narrower (an undercut for a scraper), limited so the bottom still extends at least 0.5 mm beyond the support bases; 0 gives a vertical edge. Raft enabled, merged/separate, height (default 1 mm), margin (default 2 mm), chamfer (−10 to 10 mm) and lift SHALL be plate-wide settings in a collapsible Raft and lift section of the Supports panel. Adding the first support to a model SHALL lift it; removing its last support SHALL leave the model where it is.

#### Scenario: First support lifts the model
- **WHEN** the user adds the first support to a model resting on the plate
- **THEN** the model is lifted so its lowest point is the lift height above the raft top, and the support stands on the raft

#### Scenario: Separate raft pads
- **WHEN** the raft is set to separate and a model has two columns 12 mm apart
- **THEN** each column stands on its own pad and the plate between them stays empty

#### Scenario: Delete with X
- **WHEN** two supports are selected and the user presses X
- **THEN** both are removed in one undoable step

#### Scenario: No raft
- **WHEN** the raft is disabled
- **THEN** support bases stand directly on the plate

#### Scenario: Negative chamfer
- **WHEN** the chamfer is −0.5 mm and the raft is sliced
- **THEN** the first raft layer is 0.5 mm narrower on each side than the top raft layer

### Requirement: Support profiles
Support geometry SHALL come from support profiles, shown in collapsible sections: **Tip** (contact diameter,
penetration, tip length), **Stem** (stem diameter, branch diameter, maximum branch angle from vertical), **Base**
(base diameter, base height) and **Bracing** (brace diameter, maximum distance between braced trunks, maximum trunk
length without a brace, maximum braces per trunk, maximum brace angle). Whether each section is expanded SHALL be
remembered. Built-in
profiles Light (contact 0.25 mm, stem 0.8 mm, branch 0.6 mm, brace 0.5 mm), Medium (0.35 mm, 1.0 mm, 0.7 mm, 0.6 mm)
and Heavy (0.5 mm, 1.4 mm, 1.0 mm, 0.8 mm) SHALL be provided (penetration 0.2 mm, tip length 2 mm, maximum branch
angle 45°; bracing 10 mm distance, 10 mm length, 2 braces for Light and Medium, 12 mm, 12 mm, 3 for Heavy, maximum
brace angle 45°). The user
SHALL be able to edit values on the fly (used for new supports and branches), save to a user profile, save as a new
profile, delete user profiles, and **export a profile to a JSON file and import profiles from such files**. Placed
supports SHALL keep the values they were created with; a new branch SHALL use the values of its support.

#### Scenario: Export and import
- **WHEN** the user exports a support profile and imports the file on another computer
- **THEN** the profile appears there with the same values

#### Scenario: Profile edit does not change placed supports
- **WHEN** the user changes the stem diameter after placing supports
- **THEN** existing supports keep their stem diameter and new supports use the new one

#### Scenario: Profile without the new fields
- **WHEN** a support profile JSON file without branch diameter, maximum angle or the bracing fields is imported
- **THEN** it gets the Medium values for those fields

#### Scenario: Collapsed section remembered
- **WHEN** the user collapses the Tip section and restarts the application
- **THEN** the Tip section is still collapsed and the other sections are as they were

### Requirement: Supports follow the model
Support tips, trunk tops and branch nodes SHALL be stored on the model (tips and trunk tops in model coordinates,
nodes as heights below the trunk top). Moving a model, changing its lift or rotating it about the Z axis SHALL move
its supports with it unchanged. Rotating it about another axis or scaling it SHALL keep the tips on the same surface
points and the trunk tops on the same model points, rebuild the trunks vertically and mark the model as "changed
after supports were placed"; the mark SHALL be shown in the model list until the supports are removed and SHALL be
stored in project files. Supports whose tip ends up facing into the model or below the raft after such a change
SHALL be highlighted as invalid and excluded from slicing, with a count in the panel.

#### Scenario: Rotation about Z
- **WHEN** a model with tree supports is rotated 90° about Z
- **THEN** the supports, including branches, rotate with it and no mark is shown

#### Scenario: Tilt
- **WHEN** a model with supports is rotated 20° about X
- **THEN** the trunks are rebuilt vertically from the same model points, the model is marked as changed after
  supports were placed, and invalid supports are highlighted

### Requirement: Support history
Adding, deleting, bridging, dragging (tips, trunks, nodes), moving (G), adding and removing branches and applying a
profile to supports, and changing the raft/lift settings SHALL be undoable steps of the scene history (one step per
action, however long a drag or move lasts; one step per added branch).

#### Scenario: Undo a deletion
- **WHEN** the user deletes ten selected supports and presses Ctrl+Z
- **THEN** the ten supports are back

#### Scenario: Undo a G move
- **WHEN** the user moves five selected supports with G and confirms
- **THEN** one Ctrl+Z puts all five back

#### Scenario: Undo a branch
- **WHEN** the user adds three branches with E and presses Ctrl+Z once
- **THEN** the last branch is removed and the other two stay

### Requirement: Supports in slicing and export
Slicing SHALL include the valid supports and rafts of all models; the slice result SHALL become outdated when supports or raft/lift settings change. Exported printer files SHALL contain them.

#### Scenario: Layer through the raft
- **WHEN** a model with supports and a raft is sliced
- **THEN** the first layers show the raft and the layers above show the support stems

### Requirement: Support performance
Placing a support or a branch SHALL show it within one frame (ray cast and geometry update under 5 ms for a
2 M-triangle model with 1,000 supports with three branches each on the reference machine). Building the BVH SHALL
not block the UI thread. Orbiting a model with 2,000 supports SHALL stay at the display refresh rate.

#### Scenario: Many supports
- **WHEN** a model has 2,000 supports
- **THEN** placing another one updates within a frame and orbiting stays smooth

#### Scenario: Many branches
- **WHEN** a model has 1,000 supports with three branches each
- **THEN** adding a branch or dragging a node updates within a frame

### Requirement: Move supports with G
With supports selected, pressing G SHALL start a move: the selected supports, whole (trunks, nodes, bases and all
tips), follow the cursor by a common offset (the movement of the surface point under the cursor since G); trunks
move by the offset and each tip is projected back onto the surface of its model along the view direction. A click or
Enter SHALL confirm, Esc or the right button SHALL cancel and restore the supports. A support with a tip that has no
surface under its new position SHALL stay where it was, and the panel SHALL say how many supports could not move.
Navigation (SpaceMouse) SHALL keep working during the move.

#### Scenario: Move a group
- **WHEN** three supports are selected, the user presses G, moves the mouse by 5 mm on the model and clicks
- **THEN** the three supports moved by about 5 mm, their tips along the surface, and were rebuilt

#### Scenario: Move a tree
- **WHEN** a support with two branches is moved with G
- **THEN** the trunk and all three tips move together

#### Scenario: Cancel
- **WHEN** the user presses G, moves the mouse and presses Esc
- **THEN** the supports are where they were and no undo step was added

### Requirement: Apply profile to selected supports
The profile section SHALL have an "Apply to selected" button, enabled while supports are selected, that sets the
current profile values (including unsaved edits) on all selected supports as one undo step. Editing profile fields
SHALL NOT change placed supports.

#### Scenario: Thicker stems for a group
- **WHEN** the user selects four supports, switches the profile to Heavy and clicks "Apply to selected"
- **THEN** the four supports get the Heavy values and the other supports keep theirs

### Requirement: Active support
One of the selected supports SHALL be active: the last one selected (click or Ctrl+click) or placed. The active
support SHALL be drawn in its own highlight color, distinct from the other selected supports (as in Blender).
Removing the active support from the selection SHALL make the most recently selected remaining one active.

#### Scenario: Several selected
- **WHEN** the user Ctrl+clicks three supports in turn
- **THEN** all three are drawn as selected and the third one in the active color

#### Scenario: Last placed
- **WHEN** the user places a support
- **THEN** it is the only selected support and it is active

### Requirement: Branches with E
Pressing E with an active column or model-to-model support SHALL start adding branches: each click on a model SHALL
add a tip at the clicked surface point (with a ghost preview under the cursor) joined by a branch to a node on the
active support's trunk. The node SHALL be the highest point of the trunk, not above the trunk top, at which the
branch is not steeper than the support's maximum branch angle. A branch that cannot reach the trunk at an allowed
angle above the base, or that would start below its node, SHALL not be added, and the reason SHALL be shown. E SHALL
stay active for further clicks until Esc, the right button, or a tool change. E on a bridge or without an active
support SHALL do nothing but explain why.

#### Scenario: Grow branches
- **WHEN** a column is active, the user presses E and clicks two points 6 mm beside the trunk
- **THEN** two branches to the trunk are added at 45° or less from vertical, and E is still active

#### Scenario: Too far
- **WHEN** E is active and the user clicks a point so far from the trunk that a 45° branch would meet it below the base
- **THEN** no branch is added and the panel says the point is too far from the trunk

#### Scenario: Bridge active
- **WHEN** a bridge is the active support and the user presses E
- **THEN** no branch mode starts and the panel says branches need a column

### Requirement: Free edit tool
The Free edit tool SHALL show handles at the trunk top and at every branch node of the selected supports. Dragging a
handle SHALL move it up or down along the trunk (live rebuild, one undo step per drag, Esc or right button cancels);
a node SHALL stay below the start of its branch and above the base, and the trunk top SHALL stay above every node
and stay at least 0.5 mm below the contact point of the main tip (whose cone ends at the trunk top). Handles SHALL be large enough to grab easily (about 16 px).
Clicking a branch tip SHALL select that branch, and X or Delete SHALL then remove the branch instead of the support.
Clicking elsewhere on a support SHALL select the support as in Edit.

#### Scenario: Lower a node
- **WHEN** the user drags a branch node 3 mm down in Free edit
- **THEN** the node moves down the trunk, the branch becomes less steep, and one Ctrl+Z puts it back

#### Scenario: Node limits
- **WHEN** the user drags a node above the start of its branch
- **THEN** the node stops just below it

#### Scenario: Trunk top of a plain column
- **WHEN** the user drags the trunk top of a column without branches up or down in Free edit
- **THEN** the trunk top and the end of the tip cone move together (the cone gets shorter or longer); going up, it
  stops 0.5 mm below the contact point

#### Scenario: Remove a branch
- **WHEN** the user clicks a branch tip in Free edit and presses X
- **THEN** only that branch is removed and the support stays

### Requirement: Steep warning
A main tip cone (with a moved trunk top) or branch steeper than the support's maximum branch angle SHALL be drawn in a warning color distinct
from invalid (red) supports, and the panel SHALL show how many supports have steep parts. Steep supports SHALL still
be sliced and exported.

#### Scenario: Tip dragged far
- **WHEN** the user drags a column tip 5 mm sideways while the trunk top is 1 mm below the contact
- **THEN** the tip cone is drawn in the warning color, the panel counts one steep support, and slicing includes it

### Requirement: Cross bracing
Columns of a model that stand on the raft or the plate SHALL be tied to neighbouring columns of the same model by
X braces when their trunks are long. A pair of trunks SHALL be braced when their axes are at most the brace maximum
distance apart and their common span (above the bases, below the lower trunk top) is longer than the maximum length
without a brace; the span SHALL then be divided into equal bays no longer than that length, each with two crossing
diagonal braces of the brace diameter. Diagonals SHALL be no flatter than the maximum brace angle from vertical
(default 45°): when the trunks are far apart the bays SHALL be made taller, even beyond the maximum length without a
brace, and a pair whose common span is too short for one such bay SHALL NOT be braced. Each trunk SHALL have at most
its maximum number of braced neighbours, nearest first. Diagonals that would pass through the model SHALL be left
out. A pair uses the smaller distance, length, angle and diameter of its two supports. Braces SHALL be shown in the Support stems view category, SHALL NOT be pickable, and
SHALL be sliced and exported with the supports. A maximum of 0 braces per trunk SHALL turn bracing off for that
support.

#### Scenario: Two long trunks
- **WHEN** two columns 6 mm apart have 25 mm of common trunk and the brace settings are 10 mm distance, 10 mm length,
  2 braces
- **THEN** they are joined by three bays of X braces, each about 8.3 mm high

#### Scenario: Distant trunks
- **WHEN** two columns 10 mm apart have 25 mm of common trunk with a 10 mm maximum length and a 45° maximum angle
- **THEN** they are joined by two bays of 12.5 mm, so no diagonal is flatter than 45°

#### Scenario: Short trunks
- **WHEN** two columns 6 mm apart have 8 mm of common trunk with a 10 mm maximum length
- **THEN** no braces are added

#### Scenario: Link limit
- **WHEN** five columns stand 5 mm from a central column whose maximum is 2 braces
- **THEN** the central column is braced to its two nearest neighbours only

#### Scenario: Brace through the model
- **WHEN** a part of the model hangs between two long trunks
- **THEN** the diagonals that would cross it are left out and the others remain

#### Scenario: Braces follow edits
- **WHEN** a braced support is deleted or moved
- **THEN** the braces are rebuilt at once and undo brings the previous braces back
