## 1. Core placement math

- [x] 1.1 Add double-precision `Vec2d`/`Vec3d`/`Mat3d` (multiply, transpose, rotation about axis, scale) to core math with unit tests
- [x] 1.2 Add `core::Placement`, `worldMatrix()` (translation solved from bounds per D1), `eulerFromRotation()` with gimbal-lock handling and normalization to (−180°, 180°], `rotateAboutPlateAxis()`; unit tests: identity, single-axis, combined rotations round-trip through Euler, gimbal lock, Apply keeps the world matrix, Reset
- [x] 1.3 Add `core::transformedBounds()` (parallel `std::jthread` reduction, single-threaded below a threshold) and `volumeViolations()`; unit tests against a naive reference, and `bounds_perf_test` (2 M triangles, prints ms, asserts ≤ 50 ms)
- [x] 1.4 Add `core::History<T>` (push with merge key + time window, undo, redo, clear, canUndo/canRedo); unit tests incl. merge window and redo truncation

## 2. Settings: default unit

- [x] 2.1 `SettingsStore`: `import/defaultUnit` (mm|cm|inch, invalid → mm) with tests; `Preferences.importDefaultUnit` with apply/revert/restore defaults
- [x] 2.2 "Import" page in the Preferences window; extend `--self-test-preferences` / `gui.prefs` to cover it

## 3. Controller and rendering

- [x] 3.1 `TransformController` QML singleton: placement + history for the current model, properties for all fields and enabled states, actions from D3, reset on model load with the default unit, inch-hint condition
- [x] 3.2 Renderer: model matrix in the mesh and pick UBOs, red tint when out of volume, upload counter for tests; fit-to-view uses world bounds
- [x] 3.3 Wire `ViewportItem` ↔ `TransformController` (mesh pointer on load, `placementChanged` → update); verify zoom-to-cursor on a moved and rotated model (`--self-test-zoom` variant)

## 4. UI

- [x] 4.1 Mode bar in `Main.qml` with Transform active and Supports/Slice disabled with tooltip; right panel area via `StackLayout`
- [x] 4.2 `NumberField.qml` (dot/comma, Enter/focus-loss commit, Escape revert, wheel/arrow steps, Shift ×10)
- [x] 4.3 `TransformPanel.qml` Move section (X/Y/Z, Center, Drop to plate, Keep on plate)
- [x] 4.4 Rotate section (fields, −/+ per axis, step field with 90/45/15 presets)
- [x] 4.5 Scale section (percent + mm per axis, Proportional, unit selector), Apply/Reset footer, volume warning
- [x] 4.6 Inch hint banner (accept / dismiss / auto-dismiss); *Edit → Undo/Redo* actions that do not steal undo from focused text fields

## 5. Verification

- [x] 5.1 `--self-test-transform` dev option: scripted move/rotate/scale/apply/undo, checks placement values, no vertex re-upload and that frames are produced; add `gui.transform` CTest (Xvfb) and a screenshot of the panel for review
- [x] 5.2 Run all tests in `release` and `dev` (ASan/UBSan, -Werror); measure `transformedBounds` and orbit FPS after a transform on the 2 M triangle model; record in `docs/perf/transforms.md`
- [x] 5.3 Update README/CLAUDE.md (Transform mode, shortcuts, new dev option)
- [x] 5.4 Manual check with the user: fields, quick rotations, Apply/Reset, units + inch hint on `leaf_mug.stl`, undo/redo, volume tint, overall feel of the mode bar and panel
