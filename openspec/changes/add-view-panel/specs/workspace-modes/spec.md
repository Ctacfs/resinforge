## MODIFIED Requirements

### Requirement: Common left panel
The main window SHALL show a left panel whose content is the same in every mode, next to the viewport, while the
right panel shows the active mode's controls. The left panel SHALL contain two blocks with collapsible headers: View
(display categories, view commands, SpaceMouse status) on top and Plates (the plate with its models) below it. The
panels SHALL always be drawn on top of the viewport content. The top bar SHALL keep Open, the mode buttons and the
printer selector.

#### Scenario: Switching modes keeps the left panel
- **WHEN** the user switches from one mode to another
- **THEN** the left panel and its content stay unchanged and only the right panel changes

#### Scenario: Collapse a block
- **WHEN** the user collapses the View block
- **THEN** only its header stays, the Plates block takes the freed height, and the state persists between runs
