## 1. Slicing

- [x] 1.1 `SliceController` auto mode: bound to the Slice mode, debounced slice on entering and on fingerprint changes, hold after a user cancel, empty plate not sliced
- [x] 1.2 Shared result: `adopt(result, fingerprint)` in `SliceController` and `IslandController`, offered when a slice finishes; current adopted result shown without a job

## 2. UI

- [x] 2.1 `SlicePanel.qml`: no Slice button while current or slicing; progress + Cancel; "Not sliced" + Slice after a cancel; Export disabled while slicing

## 3. Tests and docs

- [x] 3.1 Self-tests: slice on entering, re-slice only after a committed layer height (not while typing), debounce (two quick changes → one slice), cancel holds, Export disabled while slicing; island check → Slice shows the result without a job, and back
- [x] 3.2 README, CLAUDE.md
- [x] 3.3 Manual check by the user
