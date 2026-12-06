# supports Specification

## Purpose
Manual supports: columns, model-to-model and bridge supports, Place/Edit tools, raft and lift, support profiles, behavior on transforms, history, slicing and performance.

## Requirements
### Requirement: Support types
The system SHALL offer three kinds of supports, each attached to a model:
- **column**: a tip on the model surface (contact disc penetrating the model, cone along the surface normal) and a vertical stem down to the raft, ending in a widened base;
- **model-to-model**: placed automatically instead of a column when the vertical path from the tip down is blocked by the same or another model; the stem ends on the model surface below with a small tip;
- **bridge**: created by picking two points on the model; each end has a tip along its surface normal and the tips are joined by a straight stem.
A support whose geometry cannot be built (e.g. a tip below the raft top, or a bridge whose ends are closer than their tips) SHALL not be created, and the reason SHALL be shown.

#### Scenario: Column
- **WHEN** the user places a support under an overhang with nothing below it
- **THEN** a column from the clicked point down to the raft is created

#### Scenario: Blocked path
- **WHEN** the user places a support whose way down hits another part of the model
- **THEN** a model-to-model support ending on that part is created

#### Scenario: Bridge
- **WHEN** the user chooses the bridge tool and clicks two points on the model
- **THEN** a support joining the two points is created, and the first point is shown as pending until the second click (Esc cancels)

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

### Requirement: Model-only placement
The Place tool SHALL have a "Model only" option. When enabled, clicks SHALL pass through existing supports to the model surface behind them; when disabled, a click on a support SHALL select it instead of placing.

#### Scenario: Adding among many supports
- **WHEN** "Model only" is enabled and the user clicks where an existing support covers the model
- **THEN** a new support is placed on the model surface behind it

### Requirement: Raft and lift
A model with supports SHALL be lifted above the raft by the lift height (default 5 mm), and the supports of each model SHALL stand on a raft with a thickness and a chamfered edge. The raft SHALL be either merged (default: the outline, convex hull, of the support bases expanded by a margin) or separate (a pad under each support base, its radius expanded by the margin). Raft enabled, merged/separate, thickness (default 1 mm), margin (default 2 mm), chamfer and lift SHALL be plate-wide settings in the Supports panel. Adding the first support to a model SHALL lift it; removing its last support SHALL leave the model where it is.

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

### Requirement: Support profiles
Support geometry SHALL come from support profiles: tip contact diameter, penetration, tip length, stem diameter, base diameter and base height. Built-in profiles Light (contact 0.25 mm, stem 0.8 mm), Medium (0.35 mm, 1.0 mm) and Heavy (0.5 mm, 1.4 mm) SHALL be provided (penetration 0.2 mm, tip length 2 mm). The user SHALL be able to edit values on the fly (used for new supports), save to a user profile, save as a new profile, delete user profiles, and **export a profile to a JSON file and import profiles from such files**. Placed supports SHALL keep the values they were created with.

#### Scenario: Export and import
- **WHEN** the user exports a support profile and imports the file on another computer
- **THEN** the profile appears there with the same values

#### Scenario: Profile edit does not change placed supports
- **WHEN** the user changes the stem diameter after placing supports
- **THEN** existing supports keep their stem diameter and new supports use the new one

### Requirement: Supports follow the model
Support tips SHALL be stored on the model (model coordinates). Moving a model, changing its lift or rotating it about the Z axis SHALL move its supports with it unchanged. Rotating it about another axis or scaling it SHALL keep the tips on the same surface points, rebuild the stems and mark the model as "changed after supports were placed"; the mark SHALL be shown in the model list until the supports are removed and SHALL be stored in project files. Supports whose tip ends up facing into the model or below the raft after such a change SHALL be highlighted as invalid and excluded from slicing, with a count in the panel.

#### Scenario: Rotation about Z
- **WHEN** a model with supports is rotated 90° about Z
- **THEN** the supports rotate with it and no mark is shown

#### Scenario: Tilt
- **WHEN** a model with supports is rotated 20° about X
- **THEN** the stems are rebuilt from the same surface points, the model is marked as changed after supports were placed, and invalid supports are highlighted

### Requirement: Support history
Adding, deleting, bridging, dragging, moving (G) and applying a profile to supports, and changing the raft/lift settings SHALL be undoable steps of the scene history (one step per action, however long a drag or move lasts).

#### Scenario: Undo a deletion
- **WHEN** the user deletes ten selected supports and presses Ctrl+Z
- **THEN** the ten supports are back

#### Scenario: Undo a G move
- **WHEN** the user moves five selected supports with G and confirms
- **THEN** one Ctrl+Z puts all five back

### Requirement: Supports in slicing and export
Slicing SHALL include the valid supports and rafts of all models; the slice result SHALL become outdated when supports or raft/lift settings change. Exported printer files SHALL contain them.

#### Scenario: Layer through the raft
- **WHEN** a model with supports and a raft is sliced
- **THEN** the first layers show the raft and the layers above show the support stems

### Requirement: Support performance
Placing a support SHALL show it within one frame (ray cast and geometry update under 5 ms for a 2 M-triangle model with 1,000 supports on the reference machine). Building the BVH SHALL not block the UI thread. Orbiting a model with 2,000 supports SHALL stay at the display refresh rate.

#### Scenario: Many supports
- **WHEN** a model has 2,000 supports
- **THEN** placing another one updates within a frame and orbiting stays smooth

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
