# Design

## Context

See proposal.md and `specs/printer-profiles`. Today `src/app/printerprofile.h` holds a constexpr
`kPhotonMono4K` used by `main.cpp` (scene build volume), `viewportitem.cpp` (plate/scene bounds, printer
name) and `viewportrenderer.cpp` (plate geometry built once).

## Goals / Non-goals

Goals: switchable, persistent printer profiles; PrusaSlicer INI import/export; the plate follows the
current printer. Non-goals: see proposal (resin profiles, slicing, closed formats).

## Decisions

### D1. Profile model in core (Qt-free)
`core/printer.hpp`:
```cpp
enum class ImageOrientation { Landscape, Portrait };
struct PrinterProfile {
    std::string name, vendor, model, notes;
    int resolutionX, resolutionY;       // px
    double screenWidthMm, screenDepthMm; // mm
    double buildHeightMm;
    bool mirrorX, mirrorY;
    ImageOrientation orientation;
    std::string outputFormat;           // "pwmb"
    std::map<std::string, std::string> extra; // unknown keys, preserved
    double pixelWidthUm() const; double pixelDepthUm() const;
    BuildVolume buildVolume() const;
    std::vector<FieldError> validate() const;
};
PrinterProfile photonMono4K(); // built-in default, also the fallback for missing fields
```
Portrait orientation follows PrusaSlicer's meaning (the output image is rotated by 90°); the screen size
fields always describe the plate's X (width) and Y (depth) as seen in the viewport. It matters only for
export later; here it is stored and round-tripped.

### D2. PrusaSlicer INI (Qt-free)
`core/prusa_ini.hpp`: a small parser for `key = value` lines, `[type:name]` sections, `#`/`;` comments,
and `; resinforge.<key> = <value>` extension lines; plus `importPrinters(text) -> ImportResult` and
`exportPrinter(profile) -> std::string`.

Key mapping (verified against PrusaSlicer's `test_sla.ini` and `ConfigDefsSLA.cpp` on master):

| ResinForge | PrusaSlicer |
|---|---|
| resolutionX / Y | `display_pixels_x` / `display_pixels_y` |
| screenWidthMm / DepthMm | `display_width` / `display_height` |
| buildHeightMm | `max_print_height` |
| mirrorX / Y | `display_mirror_x` / `display_mirror_y` (0/1) |
| orientation | `display_orientation` (`landscape` / `portrait`) |
| name | `printer_settings_id`, else the bundle section name, else the file name |
| model / notes | `printer_model` / `printer_notes` (`\n` escapes) |
| vendor | `; resinforge.vendor` (Prusa keeps the vendor in bundles' vendor sections) |
| outputFormat | `sla_archive_format` when PrusaSlicer knows the format (`SL1`, `SL1SVG`, `pwmx`, `pwmo`, `pwms`), else `SL1` plus `; resinforge.output_format` |

Export also writes `printer_technology = SLA` and `bed_shape = 0x0,Wx0,WxH,0xH`. Single-config files: printer keys are taken from the flat file when
`printer_technology = SLA`. Bundles: sections `[printer:<name>]` with `printer_technology = SLA` (confirmed with PrusaSlicer 2.9.7's
vendor bundle `AnycubicSLA.ini`, which also shows `display_width` always pairing with `display_pixels_x`).
Sections whose name starts with `*` are abstract parents (only used through `inherits`) and are not offered. `inherits` (possibly several,
`;`-separated) is resolved within the bundle, depth-first, with cycle protection. The result lists
defaulted fields and ignored keys for the user.

### D3. Storage
`settings/PrinterProfileStore` (Qt Core): built-in profiles come from code (`core::photonMono4K()`; no resource
plumbing needed for one profile), user profiles are `QStandardPaths::AppDataLocation/profiles/printers/<slug>.json`:
```json
{ "format": 1, "kind": "printer", "name": "...", "resolution": [3840, 2400],
  "screenMm": [134.4, 84.0], "buildHeightMm": 165, "mirror": [false, false],
  "orientation": "landscape", "outputFormat": "pwmb", "vendor": "", "model": "", "notes": "" }
```
Ids: `builtin:<slug>` and `user:<file stem>`. Unknown keys round-trip through `extra`. File names are
slugs of the name at creation with a numeric suffix on collision; renaming only rewrites the name inside the
file, so the id (and the remembered current printer) stays valid. Writes use `QSaveFile`. A `--profiles-dir <dir>` development option
(and the GUI tests) points the store at an isolated directory. The current id is saved in the settings file
(`printer/current`).

### D4. App layer
`PrinterController` (QML singleton `Printers`, created in `main()`, not default-constructible):
`profiles` (list model: id, name, builtin), `currentId`, `current` (read-only fields for display),
`select(id)`, and manager operations (`createNew`, `duplicate`, `remove`, `save(id, fields)` — also renames —,
`importPrusa(url)`, `exportPrusa(id, url)`). It emits `currentChanged(PrinterProfile)`; `SceneController`
updates its build volume (re-evaluates violations; no history step) and the viewport stores the plate size
and marks the plate geometry dirty. The renderer rebuilds the small plate/grid buffer in `synchronize`
when the size changed; model buffers are untouched.

The manager keeps edits in a QML-side copy of the fields and calls `save` to validate and persist; errors
come back per field.

File dialogs and import/export run synchronously: profile files are a few KB.

### D5. Top bar
The printer name label becomes a `ComboBox` (`objectName: "printerSelector"`) whose last entry
"Manage printers…" opens the manager and restores the previous selection.

## Implementation notes

- Verified against PrusaSlicer 2.9.7's installed vendor bundles: every SLA printer in `AnycubicSLA.ini` and
  `PrusaResearchSLA.ini` imports with the right resolution, screen size and build height; FFF-only bundles
  are refused with a message.
- Switching printers takes ~0.6 ms (GUI self-test); only the plate buffer (a few hundred vertices) is rebuilt.

## Risks / Trade-offs

- PrusaSlicer's config layout changes between versions (the master tree was recently restructured).
  Mitigation: only a handful of long-standing keys are used; unknown keys are reported, not fatal.
- Plate = screen simplification: printers with a screen larger than the usable plate will show slightly
  larger plates; a separate plate size can be added later without breaking the file format (new key).
- No undo for profile edits: Save is explicit and Revert exists; acceptable for app data.

## Migration

None: no user data exists yet. `printerprofile.h` is removed.
