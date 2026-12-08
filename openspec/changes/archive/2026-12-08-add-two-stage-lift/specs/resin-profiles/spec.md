## MODIFIED Requirements

### Requirement: Resin profile contents
A resin profile SHALL hold: a name, optional vendor, material type, colour and notes, a "best for" list of printer names, the layer height, the anti-aliasing level (1, 2, 4 or 8), the number of bottom layers, the bottom and normal exposure times, the bottom and normal light-off delays, for the bottom and the normal layers each a two-stage lift (first, slow stage: lift height and speed; second, fast stage: lift height 2 and lift speed 2, height 0 = one stage) and a two-stage retract (retract speed, then retract height 2 at retract speed 2 near the vat; the fast part is the rest of the total lift), the number of transition layers (exposure stepping from the bottom to the normal value), the XY compensation and the elephant foot compensation. Values SHALL be validated: layer height 0.01–0.30 mm, exposure 0.1–300 s, bottom layers 0–100, transition layers 0–100, delays 0–120 s, lift height 0.5–30 mm, lift height 2 0–30 mm, retract height 2 0–60 mm, speeds 0.1–20 mm/s (a file without the two-stage values loads as one stage: lift heights 2 are 0, the new retract speeds equal the retract speed, the retract heights 2 equal the first lift heights), XY compensation −0.50–+0.50 mm, elephant foot compensation 0–1.00 mm (both 0 when missing in a file), a non-empty name; invalid values SHALL be refused with the reason shown at the field.

#### Scenario: Invalid exposure
- **WHEN** the user enters an exposure of 0 s
- **THEN** the value is refused, the field shows the allowed range, and the previous value stays in effect

#### Scenario: Old profile is single-stage
- **WHEN** a resin profile saved before two-stage lifts is loaded
- **THEN** both lift heights 2 are 0 and the print time estimate is unchanged

### Requirement: Slice panel and resin selection
The Slice mode SHALL be available. Its right panel SHALL show the current resin as a drop-down list in which the resins whose "best for" list contains the current printer (matched case-insensitively against the printer profile's name or model) come first, followed by a separator and the other resins, each group sorted by name. Selecting a resin SHALL make it current immediately and SHALL be remembered across restarts (falling back to the built-in resin if the remembered one no longer exists). When the current resin is not tuned for the current printer, the panel SHALL show a non-blocking hint. The panel SHALL list the resin's parameters grouped as Layers (layer height, anti-aliasing, transition layers), Bottom layers, Normal layers (each: exposure, light-off delay, the two lift stages, the two retract stages), Size compensation and Best for, and SHALL work without models on the plate. A parameter the current printer does not support SHALL stay visible with its value but disabled, with a tooltip saying that the printer does not support it and, when its printer profile names one, what the printer uses instead.

#### Scenario: Best-for ordering
- **WHEN** the current printer is the Mono 4K and resins "A" (best for Mono 4K) and "B" (best for another printer) exist
- **THEN** the list shows "A" first, then a separator, then "B"

#### Scenario: Not tuned hint
- **WHEN** the user selects a resin whose "best for" list does not contain the current printer
- **THEN** the panel shows that the resin is not tuned for this printer, and the resin stays selected

#### Scenario: Unsupported option
- **WHEN** the current printer is the built-in Photon Mono 4K
- **THEN** the bottom light-off delay is shown disabled, and hovering it says that the Photon Mono 4K does not support it
  and uses the light-off delay of the normal layers instead
