# Proposal

## Why

In the Hollow mode every click on a model places a drain hole. Selecting a model without adding a hole is possible only
through the Plates list or by undoing the new hole, which is not obvious and easy to trip over. The user asked for a
select tool by default and an explicit "Add hole" tool.

## What Changes

- The Hollow mode gets two mouse tools: **Select** (default) and **Add hole**, switched by an "Add hole" toggle button
  in the Drain holes section and by the H key (tooltip names it).
- **Select:** a click on a model selects the model (and clears the hole selection); a click on a hole selects it as
  today (Ctrl+click adds/removes); a click on empty space clears the hole and model selection. Dragging a selected
  hole and its tilt handle work as today.
- **Add hole:** a click on a model places a hole, as today; the tool stays on until the button is released, H is
  pressed again or Esc is pressed. Clicks on holes still select them.
- Esc order becomes: drag → E (channels) → Add hole tool → hole selection.
- Entering the Hollow mode always starts in Select. E (channels) is unchanged and works from either tool.
- The panel hint text follows the active tool.

## Capabilities

### New Capabilities

### Modified Capabilities
- `hollowing`: Drain holes — holes are placed only with the Add hole tool; the Select tool selects models and holes.
- `workspace-modes`: Mode bar — the Hollow mode scenario: clicks select models unless Add hole is on.

## Impact

- `src/app/hollowcontroller.{h,cpp}`: `adding` property and tool switching, `click()` branches, `cancel()` order.
- `src/app/qml/HollowPanel.qml`: Add hole button, H shortcut, hint text.
- `src/app/qml/Main.qml` (mode switch resets the tool) if needed.
- `src/app/selftest.cpp` (`--self-test-hollow`): uses the tool; checks Select clicks.
- README, CLAUDE.md.
