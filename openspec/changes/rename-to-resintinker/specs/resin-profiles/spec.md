## MODIFIED Requirements

### Requirement: Built-in and user resin profiles
The application SHALL ship a read-only built-in resin profile "Generic Standard Resin @ Mono 4K 0.05" (best for the Anycubic Photon Mono 4K) with conservative values. User resin profiles SHALL be stored as one human-readable, versioned JSON file per profile in the user's data directory (Linux: `~/.local/share/ResinTinker/profiles/resins/`), with unknown keys preserved on save and unreadable files skipped with a warning. Application updates SHALL never modify user profiles.

#### Scenario: Broken resin file
- **WHEN** one resin profile file is not valid JSON
- **THEN** the other resin profiles are listed and a warning names the broken file

### Requirement: PrusaSlicer resin import and export
Import SHALL read SLA materials from a single exported configuration or from a bundle's `[sla_material:<name>]` sections (resolving `inherits` within the bundle, skipping abstract sections whose names start with `*`), mapping `exposure_time`, `initial_exposure_time`, `layer_height` (or `initial_layer_height`), `faded_layers`, `material_vendor`, `material_type`, `material_colour`, `material_notes`, `sla_material_settings_id` (or the section name) as the name, and `compatible_printers` as "best for". `KEY=VALUE` lines in `material_notes` as used by PrusaSlicer's Anycubic profiles (`LIFT_DISTANCE`, `LIFT_SPEED`, `RETRACT_SPEED`, `BOTTOM_LIFT_DISTANCE`, `BOTTOM_LIFT_SPEED`, `DELAY_BEFORE_EXPOSURE`, `ANTIALIASING`) SHALL be mapped too. Missing fields SHALL take the built-in resin's values and the user SHALL be told which fields were defaulted and which keys were ignored. Export SHALL write an SLA material INI that PrusaSlicer loads, with the motion values as `material_notes` `KEY=VALUE` lines and the remaining ResinTinker fields (including "best for", which is not written as `compatible_printers` because PrusaSlicer would hide the material for differently named printers) as `; resintinker.<key>` comment lines, so that a round trip keeps every field; import SHALL also read the `; resinforge.<key>` lines of files exported by ResinForge.

#### Scenario: Import a PrusaSlicer Anycubic material
- **WHEN** the user imports PrusaSlicer's Anycubic SLA bundle
- **THEN** its resins appear as user profiles with exposure, bottom exposure, layer height and the lift/retract values from their notes

#### Scenario: Resin round trip
- **WHEN** a resin is exported to INI and imported again
- **THEN** every field equals the original
