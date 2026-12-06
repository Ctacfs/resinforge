## 1. Core

- [x] 1.1 `Scene::setSupports` (by id, gesture-aware); unit tests incl. undo of a gesture
- [x] 1.2 `findIslands` (run components, previous-layer overlap, tiny regions ignored, world centers); unit tests (sphere lifted without/with a support, two islands, layer 0 not an island) and a benchmark
- [x] 1.3 `ViewSettings` overhangs/angle/islands/min island pixels + settings store; tests

## 2. Editing

- [ ] 2.1 Edit tool tip drag (end detection, owner-only ray cast, gesture, Esc/right cancel)
- [ ] 2.2 G move (start point, common offset, projection, marking, confirm/cancel)
- [ ] 2.3 Apply to selected (button, one undo step)

## 3. Feedback

- [ ] 3.1 Overhang tint in the mesh shader (uniform, Supports mode only), View block row with angle
- [ ] 3.2 `IslandController`: fingerprint, 1 s debounce, background slice + detection, cancel, results
- [ ] 3.3 Island markers (overlay) and the Supports panel list with jump-to; Islands switch in the View block
- [ ] 3.4 `--self-test-support-editing` GUI test: drag + undo + cancel, G move + cancel, apply to selected, overhang pixels, islands appear and disappear after a support, jump-to; screenshot

## 4. Finish

- [ ] 4.1 README, CLAUDE.md, perf notes
- [ ] 4.2 clang-format; release and dev suites incl. GUI tests
- [ ] 4.3 Manual check by the user
