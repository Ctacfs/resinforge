## 1. Core and settings

- [ ] 1.1 Split `SupportGeometry` into raft / stems / tips per style; slicing gets the same triangles (unit test: concatenation equals the old valid mesh volume and bounds)
- [ ] 1.2 `ViewSettings` in `SettingsStore` with validation and defaults; unit tests

## 2. Viewport

- [ ] 2.1 `RenderItem` category; viewport `ViewState`; support items per part
- [ ] 2.2 Blended pipeline, opaque-then-transparent order with back-to-front sort, opacity uniform; plate grid/outline fade and hide
- [ ] 2.3 Picking skips hidden categories (GPU pass and support CPU picking)

## 3. UI

- [ ] 3.1 QML `View` singleton; `ViewBlock.qml` (category switches, transparency slider, Fit, Reset view, SpaceMouse status)
- [ ] 3.2 Plates block (plate row, model list, Clear plate); collapsible block headers persisted; top bar cleanup
- [ ] 3.3 `--self-test-view` GUI test: hide/fade each category, persistence, clicks through hidden supports, hidden models not clickable, slice unaffected, no vertex upload on toggles; screenshot

## 4. Finish

- [ ] 4.1 README, CLAUDE.md, perf notes
- [ ] 4.2 clang-format; release and dev suites incl. GUI tests
- [ ] 4.3 Manual check by the user
