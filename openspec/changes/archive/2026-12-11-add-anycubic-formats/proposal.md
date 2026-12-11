# Proposal

## Why

ResinForge writes only `.pwma` for the Photon Mono 4K. The next step of the roadmap is experimental support for other
printers, starting with the rest of Anycubic: the same binary container is used by about twenty Anycubic machines
(Photon Mono, Mono SE, SQ, Mono X, X2, X 6K, X 6Ks, Mono 2, Mono 4, M3, M3 Plus, M3 Max, M3 Premium, M5, M5s, M5s Pro,
D2, Ultra), so most of the work already exists. The export path is hard-wired to the Anycubic writer
(`SliceController` calls `core::anycubic::*` directly, `knownOutputFormats()` lists only `pwma`), which will not scale
to CTB, GOO, SL1 and others. The user chose an internal format registry that writes ready-to-print files directly
(external converter plugins and LUMEN as an intermediate format are postponed).

## What Changes

- **Output format registry** in the core: one entry per output format (id = file extension, display name, family,
  file versions with a default, preview sizes) and one writer per format family behind a common interface (write with
  progress and cancellation, read back for checks). Export, the printer manager's format list, export blockers and
  PrusaSlicer import use the registry instead of Anycubic-specific calls.
- **Anycubic binary family, file versions 515–518**, ported from UVtools' `AnycubicFile`: the existing 515/516 writer
  gets the machine table per extension, and versions 517 (Software and Model tables) and 518 (sub-layer definitions and
  a second 330 × 190 preview) are added. 18 extensions: `pwmo`, `pwms`, `pmsq`, `pwmx`, `pmx2`, `pwmb`, `px6s`,
  `pwma`, `pm3`, `pm3m`, `pm3r`, `pm3n`, `pm4n`, `pm5`, `pm5s`, `m5sp`, `dlp`, `dl2p`. The reader handles 515–518.
- **File version per printer**: printer profiles get an optional file version (empty = the format's default for that
  machine, as in UVtools' printer profiles: e.g. Mono X 516, Mono 2 517, M5s 518).
- **Built-in experimental printer profiles** for those 19 printers (M3 Plus and Mono X 6K share `.pwmb`), with screen,
  resolution, build height and mirroring from UVtools' PrusaSlicer printer profiles, and the same unsupported resin
  options as the Mono 4K. Profiles other than the Mono 4K are marked experimental in the printer list.
- **PrusaSlicer INI import** recognises UVtools' notes (`FILEFORMAT_PWMB`, `FILEVERSION_517`) to set the output format
  and version.

## Non-goals

- Anycubic's ZIP-based family (`.pm7`, `.pm7m`, `.pwsz`, `.pm4u`, `.pp1`, `.pp1m`: M7, M7 Pro, M7 Max, Mono 4 Ultra,
  P1, P1 Max) — a separate change.
- Legacy file version 1 and the PWS encoding (Photon, Photon S, Zero, X).
- Other vendors' formats (CTB, GOO, SL1, LUMEN), external converter plugins, opening printer files as projects.
- Per-layer settings, anti-aliasing levels beyond what the slicer produces today, the Model table's support flags
  (written as "no supports" as UVtools does).
- Printing tests on machines other than the user's Mono 4K: other printers are verified by reading back and in UVtools.

## Capabilities

### New Capabilities
- `output-formats`: the registry of output formats and format families, file versions and how export, the printer
  manager and import look formats up.

### Modified Capabilities
- `file-export`: the Anycubic requirement covers the whole binary family and versions 515–518 instead of `.pwma` only;
  the unsupported-format message no longer points to `pwma`.
- `printer-profiles`: optional file version in a profile; built-in profiles for the Anycubic family, marked
  experimental; PrusaSlicer import reads UVtools' format and version notes.

## Impact

- Core: new `src/core/formats/registry.hpp` (+ `.cpp`), `formats/anycubic.*` (machine table, 517/518 tables, reader),
  `printer.*` (file version field, built-in profiles, `knownOutputFormats()` from the registry), `prusa_ini.cpp`.
- Settings: printer profile JSON gets `formatVersion`; built-ins list in `printerprofilestore.cpp`.
- App: `SliceController` export through the registry; `PrinterManager.qml` format and version selectors and the
  experimental mark; project profile checksum/diff includes the version.
- Tests: core round trips per version and per machine, registry, INI import; GUI tests for printers and slice export.
- No network use; no new dependencies.
