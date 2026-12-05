# Proposal

## Why

Resin printers cure a whole layer at once, so printing several models (or several copies of one) in
a single job costs no extra time. Today ResinForge holds exactly one model: opening a file replaces
it. Users need to put several models on the plate, see and manage them in a list, select the one to
work on, and give each its own placement.

The window also needs a stable place for things that are visible in every mode. The right panel
belongs to the active mode; a new left panel holds mode-independent content, starting with the
model list.

## What Changes

- **Left panel** (all modes): the model list with name, out-of-volume marker and a delete button per
  row; "Arrange" and "Clear plate" below it. The right panel stays mode-specific.
- **Adding models**: Open and drag & drop add models instead of replacing; several files at once.
  A new model is placed at a free spot on the plate; the camera frames the scene only when the first
  model arrives.
- **Selection**: click a model in the viewport or in the list; Ctrl/Shift+click for multiple models,
  Ctrl+A selects all, Esc or a click on empty space clears the selection. Selected models are
  highlighted in the viewport and in the list.
- **Per-model placement**: each model has its own transform, unit and inch hint. The Transform panel
  edits the selected model; with none or several selected it shows a hint instead.
- **Delete** (Delete key, row button, Clear plate), **Duplicate** (Ctrl+D; copies share mesh memory).
- **Arrange**: lays out all models in rows on the plate with a configurable spacing (default 5 mm).
- **Scene-wide undo/redo**: adding, deleting, duplicating, arranging and transforming are steps of one
  history.
- Preferences: the "Import" section becomes "Models" and gains the arrange spacing.

## Capabilities

### New Capabilities
- `scene`: the set of models on the plate — adding, the model list, selection, delete, duplicate,
  arrange, scene-wide undo/redo and multi-model performance.

### Modified Capabilities
- `workspace-modes`: left panel common to all modes.
- `model-import`: opening adds models; several files at once; a failed file leaves the scene as is.
- `model-transform`: placement per model, Transform panel follows the selection, undo/redo moves to
  the scene history.
- `viewport`: renders all models, highlights the selection, click selection; camera framing rules.
- `preferences`: "Import" renamed "Models", arrange spacing.

## Non-goals

- Transforming several selected models together (group move/rotate/scale) — later change.
- Detecting or highlighting overlapping models.
- Dense packing with rotation in Arrange.
- Renaming models, hiding models, saving the plate as a project file, copy/paste between sessions.
- Supports and slicing of several models (they arrive with their own changes and will consume the
  scene as defined here).

## Network policy

No networking is involved.

## Impact

- `src/core`: `Scene` (objects, ids, selection, snapshot history), free-spot placement and row
  arrangement — Qt-free, unit-tested.
- `src/app`: `SceneController` + list model for QML; `TransformController` reworked to edit the
  selected object through the scene; viewport renders N objects with per-object uniforms and shared
  vertex buffers, id picking for click selection; new `ScenePanel.qml`; `Main.qml` three-column layout.
- `src/settings`: `models/arrangeSpacing`; `import/defaultUnit` kept as the stored key.
- Tests: core tests for scene/history/placement helpers; GUI self-test for multi-model flows; a
  20 × 1 M triangle orbit benchmark.
