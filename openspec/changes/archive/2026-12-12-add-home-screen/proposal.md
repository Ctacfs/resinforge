# Proposal

## Why

ResinForge starts on an empty plate, and the way back to earlier work is a 10-item text list in File → Open Recent.
Models (STL files) are not remembered at all. A home screen with previews of recent projects and models makes
starting and resuming work one click, and gives the app a place for the common actions.

## What Changes

- **Home screen**, opened by a "Home" button at the left of the mode bar (it replaces the "Open…" button there; no
  keyboard shortcut). It fills the window below the mode bar (no viewport, no side panels) and is shown on start when
  ResinForge is not started with a file. Clicking a mode (or its shortcut) leaves it.
- **Three columns, left to right:**
  - **Actions**: New project, Open… (models or a project), Back to the plate (when the plate has models), Printers…,
    Preferences…, About.
  - **Projects**: cards of recent projects, most recently used first (opened or saved in ResinForge).
  - **Models**: cards of recently used model files, most recently used first (last added to the plate from a file).
- **Cards**: a preview with the name below. Hovering shows an overlay with details:
  - projects: full path, last used, last modified, file size, models count, printer and resin, the print time and
    layer count of the last slice before saving (when known), missing linked models;
  - models: full path, last used, last modified, file size, triangles, size in mm (X × Y × Z).
  - A card whose file is gone is greyed with "File not found".
  - Click: a project opens (asking about unsaved changes); a model is added to the plate and the Transform mode opens.
  - Right click: Open, Show in folder, Remove from list (the file itself is never touched).
- **Previews** are rendered on the CPU in the background (a small z-buffer renderer, isometric view, same model colour
  as the viewport):
  - projects: a `thumbnail.png` written into the `.rfproj` on save (projects saved before have a placeholder until
    saved again);
  - models: rendered from the file and cached in the user cache folder with the details above, renewed when the
    file's size or time changes.
- **Recent lists**: projects (up to 30, the File menu keeps showing 10) and models (up to 30), stored with the time
  of last use.

## Non-goals

- Search, filters, pinning, folders of models, a model library.
- Network content (news, tips, online model sites).
- Previews with supports (projects show their models as placed; supports come later).

## Capabilities

### New Capabilities
- `home-screen`: the Home screen, its actions, recent project and model cards, previews and details.

### Modified Capabilities
- `workspace-modes`: Home button in the mode bar and the screen shown on start.
- `model-import`: Open moves from the mode bar to the menu and the Home screen; files added from disk are remembered.
- `project-files`: an optional preview image in the project file and a summary of the last slice.

## Impact

- Core: `thumbnail.hpp` (Qt-free CPU renderer: triangles → RGBA image, isometric fit), unit tests and a benchmark.
- Project library: optional `thumbnail.png` and `summary` (models count, printer, resin, print time, layers) in
  `project.json`; reading them without loading the models.
- App: `HomeController` (QML `Home`: recent lists with times, card details, background preview jobs, cache),
  `qml/HomeScreen.qml`, `qml/HomeCard.qml`; `Main.qml` mode bar; `ProjectController` (summary + thumbnail on save,
  recent list with times); `SceneController` (report model files added from disk).
- Settings: `state/recentProjects` gains times (old plain lists are read), new `state/recentModels`.
- Tests: core renderer tests, project round trip with a thumbnail, GUI self-test `--self-test-home`.
