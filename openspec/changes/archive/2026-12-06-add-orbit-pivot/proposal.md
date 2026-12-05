# Proposal

## Why

The camera orbits, pans and zooms around an orbit center that only moves with "fit" or zoom-to-cursor.
To inspect a detail the user has to steer the center onto it indirectly, and zoom speed (proportional to
the distance to that center) gets very slow close to the surface. CAD tools let the user put the orbit
center on the surface with a click; ResinForge should too, and close-range speed should have a floor.

## What Changes

- Double-click on a model sets the orbit center to the surface point under the cursor; the eye stays
  where it is, so the view does not jump. Navigation (SpaceMouse and mouse) then rotates around that point
  and zooms towards it.
- Right double-click moves the orbit center to the center of the selected models, or to the plate center
  with no selection.
- An optional marker shows the orbit center while the view is moving and briefly afterwards.
- Close-range speed floor: zoom and pan speed are computed from at least a configurable distance
  (default 15 mm), so motion near the surface slows down but never crawls. This replaces the fixed 5 mm
  "dolly through" threshold.
- New Preferences section "Navigation" (applies to mouse and SpaceMouse): double-click orbit center
  on/off, show the orbit center on/off, close-range speed (minimum distance, 1–100 mm).

## Non-goals

- Automatic orbit center (placing it under the screen center on every move, as the 3Dconnexion driver
  does); can be added later as another option.
- Orbit around the selection.
- Double-click actions in the model list.

## Capabilities

### Modified Capabilities

- `viewport`: orbit center on double-click, orbit center marker, configurable close-range speed.
- `preferences`: new "Navigation" section.

## Impact

- `src/core`: `NavigationSettings` and camera speed floor; `src/settings`: new keys under `navigation/`.
- `src/app`: double-click handling and pick, marker overlay, Preferences page.
- No change for files or other platforms; defaults keep the current behavior except the higher floor.
