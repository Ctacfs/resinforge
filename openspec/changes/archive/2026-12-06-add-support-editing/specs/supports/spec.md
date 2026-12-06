## MODIFIED Requirements

### Requirement: Place and Edit tools
The Supports mode SHALL have a Place tool and an Edit tool; Tab SHALL switch between them and the active tool SHALL be shown in the panel. In Place, a click on a model SHALL add a support of the current kind with the current profile at the clicked surface point, and a ghost tip SHALL preview it under the cursor. In Edit, a click on a support SHALL select it, and pressing on the tip end of a selected support and dragging SHALL slide that end along the surface of its model (the other end of a bridge stays), rebuilding the support live; drags that start elsewhere SHALL orbit/pan as usual. In both tools Ctrl+click on a support SHALL toggle it in the selection, Delete or X (as in Blender) SHALL remove the selected supports, G SHALL start moving the selected supports, Esc SHALL clear the selection. Clicks that are drags (orbit/pan) SHALL not place or select. Models are selected through the model list in this mode.

#### Scenario: Quick selection while placing
- **WHEN** the Place tool is active and the user Ctrl+clicks a support
- **THEN** the support is selected and no new support is placed

#### Scenario: Switch tools
- **WHEN** the user presses Tab in the Place tool
- **THEN** the Edit tool becomes active

#### Scenario: Drag a tip
- **WHEN** a support is selected in the Edit tool and the user drags its tip to another point of the model
- **THEN** the tip follows the cursor on the surface, the stem is rebuilt, and one Ctrl+Z puts it back

#### Scenario: Cancel a drag
- **WHEN** the user presses Esc or the right button while dragging a tip
- **THEN** the support returns to where it was and no undo step is added

### Requirement: Support history
Adding, deleting, bridging, dragging, moving (G) and applying a profile to supports, and changing the raft/lift settings SHALL be undoable steps of the scene history (one step per action, however long a drag or move lasts).

#### Scenario: Undo a deletion
- **WHEN** the user deletes ten selected supports and presses Ctrl+Z
- **THEN** the ten supports are back

#### Scenario: Undo a G move
- **WHEN** the user moves five selected supports with G and confirms
- **THEN** one Ctrl+Z puts all five back

## ADDED Requirements

### Requirement: Move supports with G
With supports selected, pressing G SHALL start a move: the selected supports follow the cursor by a common offset
(the movement of the surface point under the cursor since G), each tip end projected back onto the surface of its
model along the view direction. A click or Enter SHALL confirm, Esc or the right button SHALL cancel and restore the
supports. A support whose new position has no surface under it SHALL stay where it was, and the panel SHALL say how
many supports could not move. Navigation (SpaceMouse) SHALL keep working during the move.

#### Scenario: Move a group
- **WHEN** three supports are selected, the user presses G, moves the mouse by 5 mm on the model and clicks
- **THEN** the three tips moved by about 5 mm along the surface and the stems were rebuilt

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
