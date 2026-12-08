## MODIFIED Requirements

### Requirement: Slicing job
Slicing SHALL run in the background on all CPU cores with a progress indication and SHALL be cancellable at any time; the interface (including the 3D view) SHALL stay responsive. Starting a new slice SHALL cancel a running one. In the Slice mode slicing SHALL start automatically: on entering the mode when there is no current result, and after a change that outdates the result once the value is committed (Enter or leaving a field; lists and buttons at once), debounced so that quick successive changes slice once; there SHALL be no Slice button while a result is current or being made. After the user cancels, no automatic slicing SHALL start until the next relevant change, and the panel SHALL show "Not sliced" with a Slice button. The result SHALL be marked outdated when models are added, removed or transformed, when the printer changes, or when the resin's layer height or anti-aliasing changes; exposure and motion changes SHALL only update the statistics. Slicing an empty plate SHALL be refused with a message.

#### Scenario: Cancel
- **WHEN** the user clicks Cancel while slicing
- **THEN** slicing stops within 200 ms and no partial result is shown

#### Scenario: Outdated result
- **WHEN** the user moves a model after slicing and comes back to the Slice mode
- **THEN** slicing starts automatically and the new result replaces the old one

#### Scenario: Slice on entering
- **WHEN** the user switches to the Slice mode with models on the plate and no current result
- **THEN** slicing starts without a click, with progress and Cancel

#### Scenario: Re-slice on commit
- **WHEN** the user types a new layer height in the Slice mode
- **THEN** nothing is sliced while typing, and slicing starts once after Enter or leaving the field

#### Scenario: Cancel holds automatic slicing
- **WHEN** the user cancels an automatic slice
- **THEN** the panel shows "Not sliced" with a Slice button, and no slicing starts until the next relevant change or
  the click

#### Scenario: Exposure change
- **WHEN** the user changes the normal exposure after slicing
- **THEN** the result stays valid and the estimated print time is updated
