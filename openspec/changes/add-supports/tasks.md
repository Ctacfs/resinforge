# Tasks

## 1. Core

- [x] 1.1 BVH (binned SAH) with nearest-hit ray cast; tests (hits vs brute force on random rays, empty mesh) and a benchmark (2 M triangles build + 10 k rays)
- [x] 1.2 Support data (`Support`, `SupportParams`, `SupportSet`, `SupportPlate`) in the scene state; add/remove/bridge/plate settings as history steps; first support lifts the model; lift/raft changes re-lift; `changedAfterSupports` on non-Z rotation or scale; tests
- [x] 1.3 Geometry: column, model-to-model (blocked path through any object), bridge, invalid detection, raft (hull + margin + chamfer); closed meshes; tests (counts, raft area, blocked path, invalid cases) and a benchmark (1,000 supports)
- [x] 1.4 Ray–capsule picking of supports; tests

## 2. Settings and project

- [ ] 2.1 `SupportProfileStore` with built-in Light/Medium/Heavy, JSON export/import; tests
- [ ] 2.2 Project format: supports, plate settings, mark; round-trip test

## 3. Application

- [ ] 3.1 `SupportController` (QML `Supports`): tools, kind, model only, pending bridge point, selection, profiles (edit on the fly, save, save as, delete, export, import), plate settings
- [ ] 3.2 Viewport: Supports-mode click/hover via CPU rays (BVH in a worker), ghost tip, Ctrl+click selection, Delete, Esc, Tab; support/selected/invalid meshes rendered without re-uploading models
- [ ] 3.3 `SupportPanel.qml` and the enabled Supports mode button; model list mark for "changed after supports"
- [ ] 3.4 Slicing and export include supports and rafts; outdated on support changes
- [ ] 3.5 Self-test `--self-test-supports` (`gui.supports`): place columns by clicks, model-only placement, bridge, Ctrl+click selection and Delete + undo, tilt marks the model, slice shows raft and stems, project round trip, timings

## 4. Docs and verification

- [ ] 4.1 README, CLAUDE.md, `docs/formats/project.md`, perf notes
- [ ] 4.2 Full release and dev suites pass; benchmarks within budget
- [ ] 4.3 Manual check by the user
