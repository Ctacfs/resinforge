## 1. Core

- [x] 1.1 `HollowState`, `DrainHole`, channels, validation, `SceneObject::hollow`, `Scene::setHollow` with gestures, duplicate copies it; tests
- [x] 1.2 Cavity grid: 2D squared EDT per layer and chunked Z pass, cap and memory limit; tests (sphere shell volume, floor and ceiling, thin part stays solid)
- [x] 1.3 Hole and channel cylinders (world geometry from tips) and their rasterization in layers; tests
- [x] 1.4 Slicer: hollowed objects sliced on their own, hollowed, cut and merged; supports untouched; tests; benchmark (time, extra memory)
- [x] 1.5 Trapped resin detection on the grid (plate closed/open, holes, channels, 1 mm³ minimum); coarse check entry point; tests

## 2. Project and settings

- [x] 2.1 Project JSON for hollow settings, holes and channels; round trip and missing keys tests
- [x] 2.2 View settings: Drain holes category, Trapped resin switch; settings tests

## 3. Application

- [x] 3.1 Mode bar: Hollow mode, Ctrl+1…4, tooltips; update self-tests using mode shortcuts
- [x] 3.2 `HollowController`: selected model settings, hole placement, selection, drag, removal, Apply to selected, E channels, undo, picking
- [x] 3.3 Hole rendering (category, normal/selected/active styles); model list marks hollowed models
- [x] 3.4 `qml/HollowPanel.qml`: shell, new hole values, selection hints, closed cavity list with framing
- [x] 3.5 Background trapped resin check in the Hollow mode; Slice panel warning; island check and slicing inputs include hollow state; outdated fingerprint includes it

## 4. Tests and docs

- [x] 4.1 GUI self-test `--self-test-hollow`: hollow ring in a layer, hole placement/drag/removal and undo, holes follow a rotation, channel on a model on the plate, trapped resin appears and disappears, supports stay solid, project round trip
- [x] 4.2 README, CLAUDE.md (self-test option, layout), `docs/perf/hollowing.md`
- [x] 4.3 Manual check by the user
