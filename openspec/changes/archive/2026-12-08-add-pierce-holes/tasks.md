## 1. Core

- [x] 1.1 `DrainHole::through`, `offset` (validation, equality); BVH bounded distance-to-surface query; tests
- [x] 1.2 `resolveHoleDepth()` (mesh exit + Hollow cavity, disc samples, offset, clamp, not-found flag); tests: box with an STL cavity, hollowed sphere, tilted hole touching with its edge, offset ±, nothing found
- [x] 1.3 Cylinders and the slicer use the resolved depth; holes-only pass for models without Hollow; tests (hole through an STL cavity box opens it; solid model with a hole has the hole in its layers)

## 2. Project

- [x] 2.1 Project keys for mode and offset; round trip; missing keys mean Manual

## 3. Application

- [x] 3.1 `HollowController`: mode/offset for new holes, values applied to the selected holes at once (offset slider: one gesture), resolved depth cache, preview depth, messages (no "not cut" note; "no inner surface within 30 mm")
- [x] 3.2 `qml/HollowPanel.qml`: Manual/Through switch, Offset field, resolved depth of the selected hole

## 4. Tests and docs

- [x] 4.1 `--self-test-hollow`: Through hole on the hollowed sphere reaches the cavity (depth ≈ wall), offset, hole on a solid model cut in a sliced layer
- [x] 4.2 README, CLAUDE.md
- [x] 4.3 Manual check by the user
