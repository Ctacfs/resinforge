# Tasks

## 1. Core: navigation settings and mapping

- [x] 1.1 Add `SpaceMouseSettings`, `MouseSettings` (defaults, `clamp()`), `Axes6` and `CameraDelta` to core; verify with unit tests for defaults and clamping
- [x] 1.2 Implement `mapSpaceMouse()` (dead zone, curve, mode, per-axis inversion, roll gating, scaling) and `mouseActionFor()`; verify unit tests: defaults reproduce the legacy formulas, camera mode negates all axes, single-axis inversion, dead zone, roll, scaling, both orbit-button settings

## 2. Settings storage

- [x] 2.1 Create the `src/settings` library with `SettingsStore` (QSettings native or explicit INI file, keys and schema version from design.md); verify a round-trip unit test with a temporary INI file
- [x] 2.2 Implement validation: unparseable numbers and unknown enum strings fall back to defaults, numbers are clamped, unknown keys are preserved on save; verify unit tests for each case

## 3. Application wiring

- [x] 3.1 Add the `Preferences` QML singleton (properties for every setting, `restoreDefaults(section)`, persistence through `SettingsStore`, `sync()` on quit) and the `--config <file>` option; verify by running with `--config` on a temp file, changing a value from QML and checking the file content
- [x] 3.2 Make `ViewportItem` use `mapSpaceMouse()`/`mouseActionFor()` and react to `Preferences` changes (remove the navigation constants); verify all unit and GUI tests still pass and navigation with default settings is unchanged (orbit benchmark and self-test-zoom output identical)

## 4. Preferences window

- [x] 4.1 Create `PreferencesWindow.qml` (non-modal window, section list, stack, single instance, `Ctrl+,` in the *Edit* menu); verify it opens with `Ctrl+,` and the main window stays navigable
- [x] 4.2 Build the SpaceMouse page (mode, roll, sensitivity/translation/rotation sliders with log mapping, dead zone, six invert checkboxes, live axis indicator with dead-zone band, "no device" note, Restore defaults); verify with a screenshot and by toggling camera mode while navigating
- [x] 4.3 Build the Mouse page (orbit button, invert wheel, zoom to cursor, orbit speed, Restore defaults); verify each option in the running app
- [x] 4.4 Add the dev option `--self-test-preferences <png>` and a `gui.prefs` CTest smoke test (screenshot of the open window, persisted change, preserved unknown key; every GUI test uses an isolated `--config`); verify it passes locally under Xvfb and in CI
- [x] 4.5 Add OK / Apply / Cancel: preview immediately, save on Apply/OK, revert on Cancel/Esc/close, Apply enabled only with unsaved changes (requested in the first review); verify with the extended `gui.prefs` test (applied change saved, reverted change not saved) and in the running app
- [x] 4.6 Regression test that settings reach the viewport (`gui.zoom-center`: zoom to cursor off → no picks); verify it fails without the Preferences → viewport wiring and passes with it

## 5. Documentation and review

- [x] 5.1 Document settings (location, `--config`, sections) in README/CLAUDE.md; verify the documented paths match the actual file written on Linux
- [x] 5.2 Hands-on review with the user: switch to camera mode and confirm the SpaceMouse matches their Blender feel, adjust defaults only if the user asks; record the outcome in the PR description
