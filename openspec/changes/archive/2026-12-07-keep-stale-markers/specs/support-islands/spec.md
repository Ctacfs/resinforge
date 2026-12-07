## MODIFIED Requirements

### Requirement: Automatic check
While Islands is on in the View block and the Supports mode is active, the check SHALL run in the background about one second after the last change
of models, supports, raft/lift, printer, layer height or the minimum island size, cancel and restart on further changes, and never block the
UI. While a check runs the panel SHALL show it; turning Islands off SHALL cancel it and hide the results. Until the
new result arrives, the last result SHALL stay visible as stale: grey markers, a dimmed list and "updating…" in the
summary. Stale markers SHALL stay attached to their model (moving, rotating and scaling with it) and SHALL disappear
when their model is removed.

#### Scenario: Re-check after a change
- **WHEN** the user places a support while Islands is on
- **THEN** about a second later the island list is updated without any action

#### Scenario: Last result while checking
- **WHEN** the user places a support while islands are shown
- **THEN** the island markers stay, drawn grey, until the new result replaces them

#### Scenario: Stale markers follow the model
- **WHEN** the user moves a model by 5 mm while its island result is stale
- **THEN** its island markers move by 5 mm with it
