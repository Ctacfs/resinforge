## MODIFIED Requirements

### Requirement: Slice panel and resin selection
The Slice mode SHALL be available. Its right panel SHALL show the current resin as a drop-down list in which the resins whose "best for" list contains the current printer (matched case-insensitively against the printer profile's name or model) come first, followed by a separator and the other resins, each group sorted by name. Selecting a resin SHALL make it current immediately and SHALL be remembered across restarts (falling back to the built-in resin if the remembered one no longer exists). When the current resin is not tuned for the current printer, the panel SHALL show a non-blocking hint. The panel SHALL list the resin's parameters grouped as Layers (layer height, anti-aliasing, transition layers), Bottom layers, Normal layers, Motion, Size compensation and Best for, and SHALL work without models on the plate. A parameter the current printer does not support SHALL stay visible with its value but disabled, with a tooltip saying that the printer does not support it and, when there is one, what the printer uses instead.

#### Scenario: Best-for ordering
- **WHEN** the current printer is the Mono 4K and resins "A" (best for Mono 4K) and "B" (best for another printer) exist
- **THEN** the list shows "A" first, then a separator, then "B"

#### Scenario: Not tuned hint
- **WHEN** the user selects a resin whose "best for" list does not contain the current printer
- **THEN** the panel shows that the resin is not tuned for this printer, and the resin stays selected

#### Scenario: Unsupported option
- **WHEN** the current printer is the built-in Photon Mono 4K
- **THEN** the bottom light-off delay is shown disabled, and hovering it says that the Photon Mono 4K does not support it
  and uses the normal light-off delay for all layers
