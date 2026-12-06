## 1. Core and settings

- [x] 1.1 Split `SupportGeometry` into raft / stems / tips per style; slicing gets the same triangles (unit test: concatenation equals the old valid mesh volume and bounds)
- [x] 1.2 `ViewSettings` in `SettingsStore` with validation and defaults; unit tests

## 2. Viewport

- [x] 2.1 `RenderItem` category; viewport `ViewState`; support items per part
- [x] 2.2 Blended pipeline, opaque-then-transparent order with back-to-front sort, opacity uniform; plate grid/outline fade and hide
- [x] 2.3 Picking skips hidden categories (GPU pass and support CPU picking)

## 3. UI

- [x] 3.1 QML `View` singleton; `ViewBlock.qml` (category switches, transparency slider, Fit, Reset view, SpaceMouse status)
- [x] 3.2 Plates block (plate row, model list, Clear plate); collapsible block headers persisted; top bar cleanup
- [x] 3.3 `--self-test-view` GUI test: hide/fade each category, persistence, clicks through hidden supports, hidden models not clickable, slice unaffected, no vertex upload on toggles; screenshot

## 4. Finish

- [x] 4.1 README, CLAUDE.md, perf notes
- [x] 4.2 clang-format; release and dev suites incl. GUI tests
- [ ] 4.3 Manual check by the user
