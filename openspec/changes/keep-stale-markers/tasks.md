## 1. Core

- [x] 1.1 `markers.hpp`: `anchorMarker` (preferred model or nearest bounds) and `markerWorld`; unit tests (anchor to
  the nearest model, follow a move and a 90° turn, preferred model)

## 2. App

- [x] 2.1 `IslandController` and `HollowController`: frames per job, anchors per result, `stale`,
  `markerPositions()`, focus on the current position; markers of removed / no longer hollowed models dropped
- [x] 2.2 Viewport shows stale markers, renderer draws them grey; Support and Hollow panels show "updating…" and dim
  the list
- [x] 2.3 Self-tests: stale island markers kept and moved with the model, stale while re-checking after a support;
  stale cavity marker while re-checking after a hole

## 3. Verification

- [x] 3.1 Release and dev (ASan/UBSan) suites pass, GUI tests serially
- [ ] 3.2 Manual check by the user: place supports on islands one by one, move a model while checking, Hollow mode
  with a hole
