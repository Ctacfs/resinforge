## 1. Core

- [x] 1.1 `core/resin.hpp/.cpp`: `ResinProfile`, validation with per-field errors, `isBestFor`, built-in generic Mono 4K profile; unit tests
- [x] 1.2 `prusa_ini`: generalized sections/inherits; `importPrusaResins` / `exportPrusaResin` incl. `material_notes` KEY=VALUE mapping and `compatible_printers`; unit tests with an excerpt of PrusaSlicer's `AnycubicSLA.ini` materials and a round trip

## 2. Storage

- [x] 2.1 Generic `ProfileStore<T>` for printers and resins; `--profiles-dir` as profiles root; current resin id and per-profile pending edits in the settings file; unit tests (existing printer tests keep passing)

## 3. App

- [x] 3.1 `ResinController` (QML `Resins`): ordered profile list (best-for first, re-sorted on printer change), current resin, effective values = stored + pending, field edit with validation, save / save as / reset / delete / keep, import / export
- [x] 3.2 `SlicePanel.qml` and enabling the Slice mode: combo with separator, modified badge, not-tuned hint, grouped fields with edited markers, best-for checklist, menu actions, unsaved-edits dialog on switching
- [x] 3.3 Panels without models: Slice panel stays enabled

## 4. Verification

- [x] 4.1 GUI self-test `--self-test-resins`: Slice mode without models, ordering and printer re-sort, not-tuned hint, edit without saving (file unchanged, marker), invalid edit refused, save as, restart restores pending edits, import of the Anycubic excerpt, delete current; CTest `gui.resins`
- [x] 4.2 Docs: README (Slice panel, resins, PrusaSlicer materials), CLAUDE.md
- [ ] 4.3 Manual check with the user
