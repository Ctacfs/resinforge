# Tasks

## 1. Core

- [x] 1.1 SHA-256 via QCryptographicHash (project library is Qt Core); known-vector test
- [x] 1.2 miniz via FetchContent (pinned by hash) and `project/zip.hpp` (write entries from memory, read entry by name, list); tests incl. a corrupt archive
- [x] 1.3 `ModelSource` on scene objects (shared by duplicates), `addPlaced`, `replaceAll`, `replaceSource`; camera state; tests (missing models are kept outside the scene, see design D3)
- [x] 1.4 `project/project.hpp` (Qt Core library `resinforge_project`): project model, JSON write/read (format/version check, unknown keys ignored), canonical profile checksums (print-relevant fields only); round-trip and newer-version tests
- [x] 1.5 Project writer/reader over the ZIP: linked and embedded sources, dedup of embedded files, linked resolution (relative, then absolute), checksum mismatch and missing-file reporting; tests

## 2. Application

- [x] 2.1 STL loader computes SHA-256 while reading; load benchmark updated (budget kept)
- [x] 2.2 `ProjectController` (QML `Project`): new/open/save/save as/save as bundle in workers with progress, `QSaveFile`, modified state (D5), window title, recent projects
- [x] 2.3 File menu, Ctrl+S / Ctrl+Shift+S, close/new/open prompts; Open and drag and drop route `.rfproj` to the project; model list ⚠ for missing/changed models with "Locate…", "Embed in project" / "Link to file"
- [x] 2.4 Printer/resin snapshots: restore on open, warning dialog with differing fields, "Use project values" / "Keep my profile", printer import from the project
- [x] 2.5 Crash recovery: background autosave, lock file, restore offer at start, `--recovery-dir`; Preferences "Project" section (interval, off switch)
- [x] 2.6 Self-test `--self-test-project` (GUI test `gui.project`): save/reopen round trip with placements, profiles and resin edits; bundle opened after deleting the STL; missing and changed linked file; profile checksum warning; modified marker and undo; recovery restore after a simulated unclean exit; UI stays responsive during save/open

## 3. Docs and verification

- [x] 3.1 README (projects), CLAUDE.md (layout, new options), `docs/formats/project.md` (format description), perf notes
- [x] 3.2 Full release and dev (ASan/UBSan) suites pass; benchmarks within budget
- [x] 3.3 Manual check by the user: save/open, bundle on another folder, missing model, changed profile warning, crash recovery
