# Proposal

## Why

A scene lives only until the application closes: models, their placement and the chosen printer and resin are
lost. That was tolerable while work meant "open and slice", but manual (and tree) supports take hours to place
and must survive a restart, a crash and a move to another computer. The user also wants several projects built
from the same model file, and, when needed, a fully self-contained bundle.

## What Changes

- New project file `.rfproj`: a ZIP container with `project.json` (scene, printer and resin references with
  value snapshots and checksums, camera) and, optionally, `models/` with embedded model files.
- Each model is either **linked** (path + SHA-256 + size, resolved relative to the project file first) or
  **embedded** (the original file bytes, stored once per shared mesh). One format covers linked projects,
  self-contained bundles and mixed projects.
- File menu: New, Open (models and projects), Save, Save As, Save As Bundle…, Recent projects; per-model
  "Embed in project" / "Link to file"; window title with the project name and an unsaved marker; prompt to save
  on close / new / open.
- Missing linked file: the project still opens with a placeholder (placement kept, ⚠, "Locate…"). Changed linked
  file (checksum differs): opens with a warning.
- Printer and resin: the project stores the profile id, a snapshot of the values used and a checksum of those
  values. When the matching local profile is missing or its checksum differs, the user is warned and can use the
  project's values (resin: as unsaved edits; printer: imported as a user profile) or keep the local profile.
- Crash recovery: periodic autosave (default every 2 minutes, configurable, can be disabled) to a recovery
  directory; after an unclean exit the application offers to restore.
- Saving and loading run in the background; writes are atomic.
- Dependency: miniz (MIT, single C file) fetched by CMake like GoogleTest; no system package.

## Capabilities

### New Capabilities

- `project-files`: the `.rfproj` format, linked/embedded models, save/open flows, profile snapshots and
  checksums, missing/changed model handling, recent projects, crash recovery.

### Modified Capabilities

- `model-import`: Open and drag and drop also accept `.rfproj`, which opens a project instead of adding models.
- `preferences`: new "Project" section with the autosave interval.

## Impact

- Core: `src/core/project.hpp` (Qt-free model, JSON (de)serialization, checksums), `src/core/zip.hpp` wrapper
  over miniz; scene objects get a source descriptor (file path, hash, embedded flag).
- App: `ProjectController` (QML `Project`), File menu, title, dialogs; controllers expose snapshot/restore hooks.
- Not included: 3MF import/export (separate change), supports/hollowing data (added by those changes), saving
  slice results.
