## 1. Core

- [ ] 1.1 `gizmo.hpp/.cpp`: modes, handles, constant-size scale, geometry builder, screen-space hit test; unit tests (hit each handle, miss, constant size)
- [ ] 1.2 Drag math (axis, plane, ring with edge-on fallback, view ring, axis/uniform scale, snapping); unit tests
- [ ] 1.3 `Placement::rotateAboutWorldAxis`; `History` gesture merge and `cancelGesture`; scene `setPlacement(..., gesture)` and `cancelGesture`; tests

## 2. App

- [ ] 2.1 `TransformController::gizmoMode`; header toggles in Move/Rotate/Scale sections; G/R/S/Esc shortcuts
- [ ] 2.2 Renderer: gizmo vertex buffer and no-depth-test pipelines; drawn after models
- [ ] 2.3 `ViewportItem`: hover highlight, handle drags, body drag (via pick), Ctrl snapping, Esc/right cancel, SpaceMouse during drag; label with value next to the cursor

## 3. Verification

- [ ] 3.1 Self-test `--self-test-gizmo`: scripted drags on X arrow, Z ring, uniform scale, body; checks values, one undo step per drag, cancel, no vertex upload; `gui.gizmo`
- [ ] 3.2 All tests in `release` and `dev`; drag timing on a 2 M model; README/CLAUDE.md
- [ ] 3.3 Manual check with the user
