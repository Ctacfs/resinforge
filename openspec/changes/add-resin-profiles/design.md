# Design

## Context

See proposal.md and the delta specs. Printer profiles (`add-printer-profiles`) introduced `core/printer`,
`core/prusa_ini`, `settings/PrinterProfileStore` and `PrinterController`. Resin profiles follow the same
pattern; the differences are on-the-fly edits in the Slice panel and the best-for ordering.

## Decisions

### D1. Profile model (core, Qt-free)
`core/resin.hpp`:
```cpp
struct LayerMotion { double exposureS, lightOffDelayS, liftHeightMm, liftSpeedMmS; };
struct ResinProfile {
    std::string name, vendor, materialType, colour /* #RRGGBB */, notes;
    std::vector<std::string> bestFor;   // printer names
    double layerHeightMm; int antiAliasing; int bottomLayers; int transitionLayers;
    LayerMotion bottom, normal; double retractSpeedMmS;
    std::map<std::string, std::string> extra;
    std::vector<FieldError> validate() const;
    bool isBestFor(const PrinterProfile&) const; // name or model, case-insensitive
};
ResinProfile genericMono4K();
```
Speeds are in mm/s (as in Anycubic's files and PrusaSlicer's Anycubic notes), times in seconds.

Built-in "Generic Standard Resin @ Mono 4K 0.05": 0.05 mm, AA 4, 6 bottom layers at 35 s, normal 2.5 s,
transition 0, light-off 1.0 s bottom / 0.5 s normal, lift 8 mm @ 1 mm/s bottom / 6 mm @ 2 mm/s normal,
retract 3 mm/s. Conservative (long bottom exposure, slow bottom lift) rather than fast.

### D2. Storage: one generic store
`PrinterProfileStore` becomes `ProfileStore<T>` (template over a small traits struct: kind string,
JSON (de)serialization, built-ins, validate), instantiated for printers and resins. Directory:
`<AppData>/profiles/resins/`. `--profiles-dir <dir>` now points at the profiles root (with `printers/` and
`resins/` below); the GUI tests keep using an isolated root. Existing printer behaviour is unchanged.

Settings file: `resin/current` (id) and `resin/pending/<id>` (JSON object of edited fields) — pending edits
are stored per profile so that "keep for later" works and restarts restore them.

### D3. Session values = stored profile + pending edits
`ResinController` (QML `Resins`) holds for the current resin: the stored profile and a `QVariantMap` of
pending field values. `effective()` merges them; that is what slicing will use. Each edit validates the
single field (via `ResinProfile::validate()` on the merged profile, filtered by field) and is refused with
the reason if invalid; accepted edits are written to the settings file (debounced 500 ms) so a crash does
not lose them. Save = store.save(merged) + clear pending; Save as = store.create(merged) + select it;
Reset = clear pending.

Switching resins with pending edits: the panel asks Save / Discard / Keep (keep leaves them in
`resin/pending/<id>`).

### D4. Best-for ordering
`Resins.profiles` returns `{id, name, builtin, bestFor: bool}` sorted best-for first, then by name; QML
renders a separator between the groups. It is re-evaluated when the printer changes (`Printers.currentChanged`).

### D5. PrusaSlicer materials
`prusa_ini` gets `importPrusaResins` / `exportPrusaResin`, reusing the section parser and `inherits`
resolution (generalized to a section kind). Mapping:

| ResinForge | PrusaSlicer |
|---|---|
| name | `sla_material_settings_id`, else section name, else file name |
| normal.exposureS / bottom.exposureS | `exposure_time` / `initial_exposure_time` |
| layerHeightMm | `layer_height` (flat export), else `initial_layer_height` |
| transitionLayers | `faded_layers` |
| vendor / materialType / colour | `material_vendor` / `material_type` / `material_colour` |
| bestFor | import: `compatible_printers` (quoted, `;`-separated); export: `; resinforge.best_for` only |
| notes | `material_notes` without the recognized `KEY=VALUE` lines |
| normal.liftHeightMm / liftSpeedMmS | notes `LIFT_DISTANCE` / `LIFT_SPEED` |
| bottom.liftHeightMm / liftSpeedMmS | notes `BOTTOM_LIFT_DISTANCE` / `BOTTOM_LIFT_SPEED` |
| retractSpeedMmS | notes `RETRACT_SPEED` |
| normal.lightOffDelayS | notes `DELAY_BEFORE_EXPOSURE` |
| antiAliasing | notes `ANTIALIASING` |
| bottomLayers, bottom.lightOffDelayS | `; resinforge.*` |

The notes convention was verified in PrusaSlicer 2.9.7's `AnycubicSLA.ini` (e.g.
`LIFT_DISTANCE=8.0\nLIFT_SPEED=2.5\n…`). `compatible_printers_condition` is reported as ignored.

### D6. Slice panel
`qml/SlicePanel.qml` in the right column for mode "slice": header with the resin combo, "modified" badge,
Save / Save as… / Reset and a "⋯" menu (Delete, Import, Export); the not-tuned hint; sections Layers,
Bottom layers, Normal layers, Motion, Best for, Info (vendor, type, colour, notes). Numeric fields reuse
`NumberField` (wheel stepping, `.`/`,`). Edited fields get an accent marker and a per-field reset on
double-click of the marker.

## Implementation notes

- Pending edits are applied by `recompute()` on top of the stored profile; entries equal to the stored value
  (edited back by hand) are dropped, so "modified" only shows real differences. Save as moves the edits into
  the new profile and clears them from the original one.
- The store template keeps file handling in `detail::` functions (`profilestore.cpp`) so only the traits are
  per-kind; existing printer tests pass unchanged.
- Verified on PrusaSlicer 2.9.7's installed bundles: the 4 Anycubic resins import with the motion values
  from their notes; all 478 materials of `PrusaResearchSLA.ini` import and validate. In PrusaSlicer a child
  section's `material_notes` replaces the parent's completely (no merge), so e.g. "Grey 23" only carries
  `LIFT_SPEED`; the other motion values fall back to the defaults, as in PrusaSlicer itself.

## Risks / Trade-offs

- Generalizing the store touches merged printer code; covered by the existing printer tests.
- Storing pending edits in the settings file mixes app state with preferences; acceptable (small, per id)
  and keeps profile files untouched until Save.
- Built-in values are generic; users must calibrate (the panel's not-tuned hint and the "Generic" name say so).

## Migration

`--profiles-dir` now names the profiles root: printers move from `<dir>` to `<dir>/printers` for the
development option only. The default location (`profiles/printers`) is unchanged, so no user data moves.
