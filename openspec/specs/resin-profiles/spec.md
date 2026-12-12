# resin-profiles Specification

## Purpose
Describe resins as switchable profiles with the print parameters (layers, exposure, motion), edit them on the fly in the Slice panel, order them by the printers they are tuned for, and exchange them with PrusaSlicer.

## Requirements
### Requirement: Resin profile contents
A resin profile SHALL hold: a name, optional vendor, material type, colour and notes, a "best for" list of printer names, the layer height, the anti-aliasing level (1, 2, 4 or 8), the number of bottom layers, the bottom and normal exposure times, the bottom and normal light-off delays, for the bottom and the normal layers each a two-stage lift (first, slow stage: lift height and speed; second, fast stage: lift height 2 and lift speed 2, height 0 = one stage) and a two-stage retract (retract speed, then retract height 2 at retract speed 2 near the vat; the fast part is the rest of the total lift), the number of transition layers (exposure stepping from the bottom to the normal value), the XY compensation and the elephant foot compensation. Values SHALL be validated: layer height 0.01–0.30 mm, exposure 0.1–300 s, bottom layers 0–100, transition layers 0–100, delays 0–120 s, lift height 0.5–30 mm, lift height 2 0–30 mm, retract height 2 0–60 mm, speeds 0.1–20 mm/s (a file without the two-stage values loads as one stage: lift heights 2 are 0, the new retract speeds equal the retract speed, the retract heights 2 equal the first lift heights), XY compensation −0.50–+0.50 mm, elephant foot compensation 0–1.00 mm (both 0 when missing in a file), a non-empty name; invalid values SHALL be refused with the reason shown at the field.

#### Scenario: Invalid exposure
- **WHEN** the user enters an exposure of 0 s
- **THEN** the value is refused, the field shows the allowed range, and the previous value stays in effect

#### Scenario: Old profile is single-stage
- **WHEN** a resin profile saved before two-stage lifts is loaded
- **THEN** both lift heights 2 are 0 and the print time estimate is unchanged

### Requirement: Built-in and user resin profiles
The application SHALL ship a read-only built-in resin profile "Generic Standard Resin @ Mono 4K 0.05" (best for the Anycubic Photon Mono 4K) with conservative values. User resin profiles SHALL be stored as one human-readable, versioned JSON file per profile in the user's data directory (Linux: `~/.local/share/ResinTinker/profiles/resins/`), with unknown keys preserved on save and unreadable files skipped with a warning. Application updates SHALL never modify user profiles.

#### Scenario: Broken resin file
- **WHEN** one resin profile file is not valid JSON
- **THEN** the other resin profiles are listed and a warning names the broken file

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

### Requirement: On-the-fly edits
Changing a parameter in the Slice panel SHALL apply to the current session immediately without writing the profile file. Changed fields SHALL be marked, and the profile SHALL be shown as "modified". The user SHALL be able to *Save* the edits into the profile (user profiles only), *Save as…* a new user profile (with a unique name), or *Reset* to the stored values. Unsaved edits SHALL survive a restart. Selecting another resin while edits are pending SHALL ask whether to save, discard or keep them for later (kept edits are restored when the resin is selected again).

#### Scenario: Edit without saving
- **WHEN** the user changes the normal exposure from 2.5 to 2.2 s
- **THEN** the session uses 2.2 s, the field is marked, the profile shows "modified", and the profile file is unchanged

#### Scenario: Save as
- **WHEN** the user edits the built-in resin and chooses *Save as…* with the name "My grey"
- **THEN** a user profile "My grey" with the edited values exists, it is current, and the built-in resin is unchanged

#### Scenario: Restart with pending edits
- **WHEN** the application is closed with unsaved edits and started again
- **THEN** the same resin is current and the edits are still applied and marked

### Requirement: Resin profile actions
The Slice panel SHALL offer Delete (user profiles, with confirmation; deleting the current resin selects the built-in one), Import PrusaSlicer… and Export PrusaSlicer…, and editing of the "best for" list as a checklist of the known printer profiles (names that match no known printer are kept and shown).

#### Scenario: Edit best for
- **WHEN** the user ticks a second printer in the "best for" checklist and saves
- **THEN** the resin is listed first for both printers

### Requirement: PrusaSlicer resin import and export
Import SHALL read SLA materials from a single exported configuration or from a bundle's `[sla_material:<name>]` sections (resolving `inherits` within the bundle, skipping abstract sections whose names start with `*`), mapping `exposure_time`, `initial_exposure_time`, `layer_height` (or `initial_layer_height`), `faded_layers`, `material_vendor`, `material_type`, `material_colour`, `material_notes`, `sla_material_settings_id` (or the section name) as the name, and `compatible_printers` as "best for". `KEY=VALUE` lines in `material_notes` as used by PrusaSlicer's Anycubic profiles (`LIFT_DISTANCE`, `LIFT_SPEED`, `RETRACT_SPEED`, `BOTTOM_LIFT_DISTANCE`, `BOTTOM_LIFT_SPEED`, `DELAY_BEFORE_EXPOSURE`, `ANTIALIASING`) SHALL be mapped too. Missing fields SHALL take the built-in resin's values and the user SHALL be told which fields were defaulted and which keys were ignored. Export SHALL write an SLA material INI that PrusaSlicer loads, with the motion values as `material_notes` `KEY=VALUE` lines and the remaining ResinTinker fields (including "best for", which is not written as `compatible_printers` because PrusaSlicer would hide the material for differently named printers) as `; resintinker.<key>` comment lines, so that a round trip keeps every field; import SHALL also read the `; resinforge.<key>` lines of files exported by ResinForge.

#### Scenario: Import a PrusaSlicer Anycubic material
- **WHEN** the user imports PrusaSlicer's Anycubic SLA bundle
- **THEN** its resins appear as user profiles with exposure, bottom exposure, layer height and the lift/retract values from their notes

#### Scenario: Resin round trip
- **WHEN** a resin is exported to INI and imported again
- **THEN** every field equals the original

### Requirement: Resin switching responsiveness
Selecting a resin and editing a value SHALL take effect within one frame (16 ms) and SHALL not block the interface; listing 100 resin profiles at startup SHALL take under 20 ms.

#### Scenario: Quick edit
- **WHEN** the user steps the exposure field with the mouse wheel
- **THEN** each step is applied and shown without visible delay
