## 1. Core

- [ ] 1.1 `InfillSettings` in `HollowState` (defaults, limits, validation, equality); fill share estimate; tests
- [ ] 1.2 Lattice membership (pillars, braces) and `InfillLattice` in `HollowLayerParams`; tests (pillar spacing, brace angle, nodes)
- [ ] 1.3 `hollowLayers`: support filter on the cavity grid across chunks, lattice pixels in the clearing step, holes cut afterwards, lattice cells solid in the union-find; tests (lattice area in a cube layer within 3 %, nothing hangs above a bottom hole, cavity stays open with a hole, no closed pockets)
- [ ] 1.4 Slicer and coarse checks pass the model's infill and anchor; benchmark variant with infill (≤ 25 % over hollowed)

## 2. Project

- [ ] 2.1 Project JSON keys for the infill; round trip and missing-keys tests

## 3. Application

- [ ] 3.1 `HollowController`: infill properties with undo gestures, estimate
- [ ] 3.2 `qml/HollowPanel.qml`: Infill section

## 4. Tests and docs

- [ ] 4.1 GUI self-test `--self-test-hollow`: infill on/off + undo, values, estimate, lattice pixels in a sliced layer, island check adds no islands, project round trip
- [ ] 4.2 CLAUDE.md, README, `docs/perf/hollowing.md`
- [ ] 4.3 Manual check by the user
