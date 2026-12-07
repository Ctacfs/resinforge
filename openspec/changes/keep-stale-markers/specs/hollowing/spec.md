## MODIFIED Requirements

### Requirement: Trapped resin check
The application SHALL find closed cavities: empty regions inside hollowed models with no path to the outside through
the layers (holes and channels open such paths; below the first layer the plate counts as closed for a model standing
on it and as open for a lifted model). Cavities smaller than 1 mm³ SHALL be ignored. While "Trapped resin" is on in
the View block and the Hollow mode is active, the check SHALL run in the background on a coarse slice about one
second after the last change, cancel and restart on further changes, use at most half of the hardware threads (navigation, including the
SpaceMouse, keeps its frame rate) and never block the UI; the Hollow panel SHALL
list closed cavities (model, volume) and a click on one SHALL frame it. Every real slice SHALL run the check and the
Slice panel SHALL show the number of closed cavities as a warning (export stays possible). Until a new result
arrives, the last one SHALL stay visible as stale (grey markers, a dimmed list, "updating…"); stale markers SHALL stay
attached to their model and SHALL disappear when the model is removed or its Hollow is turned off.

#### Scenario: No hole
- **WHEN** a lifted model is hollowed without holes
- **THEN** within about two seconds the Hollow panel lists one closed cavity

#### Scenario: Hole added
- **WHEN** a hole reaching the cavity is placed
- **THEN** the closed cavity disappears from the list

#### Scenario: Last result while checking
- **WHEN** a hole is placed while a closed cavity is shown
- **THEN** the cavity marker stays, drawn grey, until the new result removes it
