# Design

## Context

`HollowController::click()` today: E grows channels; Ctrl+click toggles holes; a click on a hole (nearer than the
surface) selects it; a click on the surface places a hole; a click on nothing clears the hole selection. The model
selection is changed only as a side effect of placing a hole.

## Goals / Non-Goals

**Goals:** placing a hole is an explicit action; selecting a model in the viewport works in the Hollow mode; one
extra key at most.

**Non-goals:** multi-model hollow editing (the panel still edits a single selected model); changes to E, dragging or
tilting.

## Decisions

### D1. A toggle, not a tool list
A checkable "Add hole" button plus H, like a sticky Blender tool. Supports has three tools in a row because they are
used all the time; here there are only two states and Select is the resting one. Alternative: Alt+click to place —
shorter, but hard to discover (rejected, see the conversation).

### D2. The tool is sticky
Add hole stays on after a placement so several holes can be placed in a row; leaving it is H, the button, or Esc.
Placing still selects the new hole and its model, so X/drag/tilt work right away.

### D3. Select clicks
- surface hit (hole not nearer): `scene.select(model)`, clear the hole selection and the message;
- hole hit: unchanged;
- nothing: clear the hole selection and `scene.clearSelection()` (as in Transform).
Ctrl+click on a model in Select does nothing (the panel works on one model).

### D4. State lives in the controller
`HollowController::adding` (property with NOTIFY `toolChanged`), reset to false when the mode is left (`setActive(false)`)
so every visit to the Hollow mode starts in Select. Starting E does not change it.

### D5. Previews
The viewport forwards hover rays to `HollowController::hover(origin, dir)` while Add hole or E is on (no button
pressed, throttled to one per frame). The controller keeps one preview `DisplayItem` (style `Preview`, drawn in the
semi-transparent pass like holes): the hole cylinder at the surface hit with the panel's diameter/depth, or the
channel cylinder from the active hole's mouth to the surface hit (off the model: toward the point of the view ray
closest to the mouth, 20 mm long, drawn but not clickable). The click uses the same
computation, so the result matches the preview. The preview hides when the cursor leaves the viewport or the tool
goes off.

### D6. Channel start
`holeCylinders`: a channel runs from the end point (+ outside offset) to the hole's contact point, replacing the
"axis point at the end point's height" rule. Existing projects keep their channel end points; their channels now
start at the mouth (the format does not change). For a hole in a bottom face this gives a channel that slopes from
the plate up to the side exit; the part below the plate does not exist, so it is an open groove there.

### D7. X for models
`Main.qml` gets an X shortcut for removing the selected models, enabled only in the Transform mode (decided in the
manual check: no accidental model removal in Hollow/Supports). Delete keeps its per-mode behavior.

## Risks / Trade-offs

- Users used to "click = hole" need one more key; mitigated by the button being in the Drain holes section and the
  hint text saying "Press Add hole (H) to place holes".
