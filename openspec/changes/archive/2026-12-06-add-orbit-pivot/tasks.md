## 1. Core and settings

- [x] 1.1 `NavigationSettings` with clamp; camera close-range floor (`setCloseRange`, `speedDistance`), dolly threshold from it; SpaceMouse and mouse pan use the floor; unit tests
- [x] 1.2 `SettingsStore` load/save of `navigation/*` with validation; tests (defaults, out-of-range, garbage)

## 2. App

- [x] 2.1 `Preferences`: navigation settings (current/applied, dirty, restore defaults, cancel); `NavigationPage.qml` first in the section list; viewport follows changes
- [x] 2.2 Double-click pivot via the pick pass (`PickPurpose::Pivot`), view does not move, miss keeps the pivot; disabled by the setting
- [x] 2.3 Orbit center marker overlay with the visibility rules from D4; disabled by the setting
- [x] 2.4 Right double-click: orbit center to the center of the selected models' bounds, plate center without a selection; self-test

## 3. Verification

- [x] 3.1 Self-test: extend `--self-test-zoom` (or a new mode) to double-click the model center and check the target moved onto the surface and the view matrix did not change; `gui.prefs` checks the new keys
- [x] 3.2 All tests in `release` and `dev`; README/CLAUDE.md
- [x] 3.3 Manual check with the user: double-click pivot with mouse and SpaceMouse, marker, close-range speed
