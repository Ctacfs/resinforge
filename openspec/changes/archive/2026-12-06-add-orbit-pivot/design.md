# Design

## Context

Camera: `core::OrbitCamera` (target, distance, orientation). Zoom-to-cursor already uses the GPU pick
pass (`ViewportItem::requestPick` with `PickPurpose::Zoom`, reading the eye-to-surface distance at a
pixel). Click selection uses the same pass (`PickPurpose::Select`, object id). `dolly()` has a fixed
5 mm "dolly through" threshold; SpaceMouse pan speed is proportional to `camera.distance()`.

## Decisions

### D1. Settings: `core::NavigationSettings`
`{ bool doubleClickPivot = true; bool showPivot = true; float closeRangeMm = 15; clamp() }` in
`navigation.hpp`, stored under `navigation/…` by `SettingsStore` (same validation rules as other
sections), exposed by `Preferences` with the usual applied/current pair (dirty, Apply/Cancel, restore
defaults). New `NavigationPage.qml`, first in the section list.

### D2. Speed floor in the camera
`OrbitCamera::setCloseRange(float mm)` replaces the constant threshold. `dolly()` keeps its logic with
the configurable threshold. A new `speedDistance() = max(distance, closeRange)` is used for SpaceMouse
pan (`spaceMouseDelta` gets it instead of `distance()`) and mouse pan (`worldPerPixelAtTarget` scaled
by it). Unit tests: step size at 2 mm equals the step at the floor; far away unchanged.

### D3. Double-click
`ViewportItem::mouseDoubleClickEvent` (left button, no drag) → `requestPick(pos, PickPurpose::Pivot)`.
On a hit at distance `d`: `p = eye + ray·d`; `camera.setTarget(p); camera.setDistance(|p − eye|)`
(orientation unchanged, so the image does not move). On a miss nothing happens. Qt delivers
press/release/double-click/release, so the first click already selected; the second release must not be
treated as another click (ignored while a double-click is being handled).

### D4. Marker
Drawn in QML, not in the renderer: `ViewportItem` exposes `pivotVisible` and `pivotPos` (target projected
to item coordinates, updated in `updatePaintNode`-time camera sync, i.e. once per rendered frame). A
`Rectangle` (8 px dot, dark outline) is placed there. "Visible" = setting on AND (camera changed in the
last 1 s OR pivot set in the last 1 s); a single-shot timer hides it. No extra frames are rendered while
idle (the timer only flips a QML property). Hidden when the target is behind the camera.

## Implementation notes

- The pivot lies off the view axis in general, so `OrbitCamera` stores it separately (`pivot()`,
  `orbitCenter()`); rotations turn the eye around it (`applyOrientation`), zoom moves the eye along the
  line to it, and the target is kept on the view axis at the pivot's depth (`syncTargetToPivot`), so
  `distance()`/`speedDistance()` still mean "depth of the orbit center". Passing the pivot clears it.
- Qt 6 delivers press, release, press, double-click, release; the double-click usually arrives while
  the selection pick of the second click is in flight, so the pivot pick is queued behind it.
- Camera motion for the marker is detected per rendered frame in `onFrameSwapped` (eye, orientation,
  orbit center compared with the previous frame); the marker position is projected on the GUI thread.

## Risks

- Double-click delay: none, Qt reports double-clicks without delaying the single click.
- Pick on software GL / R32F fallback: pivot only needs the distance, so it works with the fallback too.
