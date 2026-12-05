## 1. Core

- [x] 1.1 `core/printer.hpp/.cpp`: `PrinterProfile`, derived pixel size and build volume, validation with per-field errors, `photonMono4K()`; unit tests
- [x] 1.2 `core/prusa_ini.hpp/.cpp`: INI parser (sections, comments, `resinforge.` extension lines), single-config and bundle import with `inherits`, export; unit tests incl. PrusaSlicer's `test_sla.ini` printer values, round trip, non-SLA file, cycle in `inherits`

## 2. Storage

- [x] 2.1 `settings/ProfileStore`: built-ins from resources, user JSON files (load, skip broken with warning, save with `QSaveFile`, unique names/slugs, rename, delete, unknown keys preserved), current id in settings; `--profiles-dir` option; unit tests on a temporary directory

## 3. App

- [x] 3.1 `PrinterController` (QML `Printers`): profile list, current profile, select, manager operations, import/export; remove `printerprofile.h`
- [x] 3.2 Dynamic plate: scene build volume, viewport plate bounds and renderer plate geometry follow the current printer (no model re-upload)
- [x] 3.3 Top-bar printer selector with "Manage printers…"
- [x] 3.4 `PrinterManager.qml`: list, New/Duplicate/Rename/Delete, fields with derived pixel size, read-only built-ins, Save/Revert with field errors, unsaved-edits dialog, PrusaSlicer import (with the defaulted/ignored report) and export

## 4. Verification

- [x] 4.1 GUI self-test `--self-test-printers`: switch printer with models on the plate (plate size, volume check, no vertex upload, timing), create/duplicate/edit/save/delete in an isolated profiles dir, remembered choice; CTest `gui.printers`
- [x] 4.2 Docs: README (printers, PrusaSlicer import/export), CLAUDE.md (layout, new options)
- [x] 4.3 Manual check with the user, including an INI exported from the user's PrusaSlicer if available
