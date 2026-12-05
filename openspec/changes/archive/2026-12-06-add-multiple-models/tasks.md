## 1. Core scene

- [x] 1.1 `core::Scene`, `SceneObject`, `SceneState`: add/remove/clear/duplicate/setPlacement with snapshot history and per-object merge keys; selection helpers; unit tests (history restores placements, selection pruned after undo, duplicates share the mesh)
- [x] 1.2 `BoundsCache` keyed by object id + mesh + linear part; unit tests (move hits cache, rotate recomputes, duplicate inherits)
- [x] 1.3 Free-spot placement and row arrangement (D3, D4) as pure functions; unit tests (no overlaps, spacing respected, centered, overflow beyond the plate, full plate → center) and timing for 50 models

## 2. Settings

- [x] 2.1 `ModelSettings` with `arrangeSpacing` (0–50, default 5) in `SettingsStore` + tests; `Preferences.modelSpacing`; Preferences page renamed "Models" with the spacing field; extend `gui.prefs`

## 3. Controllers

- [x] 3.1 `SceneController` + `ModelListModel`: loading moved from `ViewportItem` (parallel, `loadingCount`, errors), actions, selection, undo/redo, inch hint per object
- [x] 3.2 Rework `TransformController` as a view of the single selected object (`selectionCount`, `hint`), merge keys per object; keep the existing QML API
- [x] 3.3 Adapt dev options and self-tests (`--grab`, `--bench-orbit`, `--self-test-zoom`, `--self-test-transform`) to the scene; add `--copies <n>`

## 4. Viewport

- [x] 4.1 Render list in `synchronize`, vertex buffers keyed by mesh pointer, dynamic-offset uniform slots, colors (D6, D8); camera framing rules (first model only; Fit frames selection or all)
- [x] 4.2 `RGBA32F` pick target with object index, fallback to `R32F`; pick purpose; click detection (< 4 px) and selection with modifiers (D7)

## 5. UI

- [x] 5.1 Three-column `Main.qml` with `ScenePanel.qml` (list, row delete, Arrange, Clear plate, empty hint, out-of-volume marker, selection highlight, Ctrl/Shift click)
- [x] 5.2 Edit menu: Delete, Duplicate, Select All; Esc clears selection; Open dialog with multiple files; multi-file drop
- [x] 5.3 Transform panel hint states ("Select a model" / "Select a single model"); inch hint names its model

## 6. Verification

- [x] 6.1 `--self-test-scene` + `gui.scene`: load two files, free-spot placement without overlap, click selection in the viewport, per-model transforms, duplicate (time, no upload), delete + undo, clear + undo, arrange; screenshot for review
- [x] 6.2 All tests in `release` and `dev` (ASan/UBSan, -Werror); `--copies 20 --bench-orbit` on a 1 M triangle model; record in `docs/perf/multiple-models.md`
- [x] 6.3 Update README/CLAUDE.md (left panel, selection, shortcuts, new dev options)

## 7. Feedback from the manual check

- [x] 7.1 Zoom stalls near the orbit center (SpaceMouse / center wheel zoom): dolly through the target; core tests
- [x] 7.2 Move "Arrange" with a spacing field into the Move section (saved preference), keep "Clear plate" in the left panel; panel hint no longer hides plate-wide controls; update `gui.scene`
- [x] 7.3 Manual check with the user: adding several models, list and viewport selection, per-model transforms, duplicate, delete, arrange, undo, feel of the three-column layout
