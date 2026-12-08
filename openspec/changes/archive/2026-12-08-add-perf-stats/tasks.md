## 1. Overlay

- [x] 1.1 `ProcessStats`: resident memory, CPU time and load per OS, sampled while active
- [x] 1.2 GPU timestamps on the window; renderer reads the last GPU time; published with the frame stats
- [x] 1.3 `PerfOverlay.qml`: last slice, memory, CPU, GPU

## 2. Fields

- [x] 2.1 `NumberField.qml`: ▲/▼ auto-repeat arrows calling `stepBy`

## 3. Tests and docs

- [x] 3.1 Self-test: overlay numbers present after slicing; an arrow click steps a field once
- [x] 3.2 README, CLAUDE.md
- [x] 3.3 Manual check by the user (memory and CPU match the system monitor; the GPU line on Windows is checked after the first release)
