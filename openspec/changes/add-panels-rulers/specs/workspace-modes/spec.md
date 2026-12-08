## REMOVED Requirements

### Requirement: Common left panel
**Reason**: The common panel moves to the right and the mode panel to the left; both become collapsible.
**Migration**: See "Common right panel".

## ADDED Requirements

### Requirement: Common right panel
The main window SHALL show the active mode's controls in a panel on the left, below the mode buttons, and a common
panel on the right whose content is the same in every mode. The common panel SHALL contain two blocks with
collapsible headers: View (display categories, view commands, SpaceMouse status) on top and Plates (the plate with its
models) below it. The panels SHALL always be drawn on top of the viewport content. The top bar SHALL keep Open, the
mode buttons and the printer selector. Each side panel SHALL collapse to a narrow tab at its edge (an arrow and the
panel's name: the active mode's name on the left, "Scene" on the right) with a button on the panel, a click on the
tab, Ctrl+[ (left) and Ctrl+] (right); the viewport SHALL take the freed width. The collapsed state of each panel SHALL
persist between runs; switching modes SHALL keep it.

#### Scenario: Switching modes keeps the common panel
- **WHEN** the user switches from one mode to another
- **THEN** the common panel on the right and its content stay unchanged and only the left panel changes

#### Scenario: Collapse a block
- **WHEN** the user collapses the View block
- **THEN** only its header stays, the Plates block takes the freed height, and the state persists between runs

#### Scenario: Collapse a side panel
- **WHEN** the user presses Ctrl+[ in the Supports mode
- **THEN** the left panel becomes a narrow tab labeled "Supports", the viewport grows by the freed width without
  reloading the models, and after a restart the left panel is still collapsed

#### Scenario: Expand from the tab
- **WHEN** the user clicks the collapsed right tab
- **THEN** the common panel is shown again with its blocks as before
