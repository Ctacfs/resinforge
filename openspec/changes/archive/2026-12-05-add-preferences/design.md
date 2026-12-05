# Design

## Context

See proposal.md for motivation and `specs/` for behavior. Today the navigation parameters are constants in `src/app/viewportitem.cpp` (`kOrbitRadiansPerPixel`, `kSmDeadZone`, `kSmCurve`, speeds), and the SpaceMouse mapping (dead zone, curve, object-mode signs, roll ignored) is inline in `ViewportItem::advanceSpaceMouse()`. There is no settings storage yet.

## Goals / Non-Goals

**Goals:**
- Navigation mapping becomes a pure, unit-tested function of (input, settings).
- One settings layer that later features (units, printer profiles, appearance) extend by adding a struct and a section.
- The Preferences UI binds to settings declaratively; every change is previewed at once and persisted on OK/Apply.

**Non-Goals:**
- A generic plug-in settings framework; sections are hand-written QML pages.

## Decisions

### Layers
```
core      NavigationSettings structs (SpaceMouseSettings, MouseSettings) + defaults + clamp()
          mapSpaceMouse(Axes6, SpaceMouseSettings, dt, distance) -> CameraDelta     (pure, no Qt)
settings  SettingsStore (Qt Core): QSettings <-> structs, validation, schema version   [new lib]
app       Preferences (QML singleton QObject): Q_PROPERTYs bound to the UI, owns SettingsStore,
          emits changed(), apply()/revert() with a `dirty` flag; ViewportItem reads Preferences; PreferencesWindow.qml
```
*Why a separate `settings` library:* load/save/validation is testable with GoogleTest and a temporary INI file, without a GUI. *Alternative:* QML `Settings` type (`QtCore.Settings`) bound straight to controls — rejected: no validation/clamping, values not typed in C++, the viewport would need to read QML state.

### Mapping semantics (core)
`mapSpaceMouse` produces a `CameraDelta { yaw, pitch, roll, panX, panY, zoomFactor }` per frame:
1. Dead zone and response curve per axis (existing curve exponent 1.6 kept as a constant).
2. Sign: object mode applies the current signs (scene follows the cap); camera mode negates all six; then per-axis inversion flips individual axes.
3. Scale: rotation axes × `sensitivity × rotationSpeed`, translation axes × `sensitivity × translationSpeed`, × `dt`; pan additionally × camera distance; zoom = `exp(tz × …)`.
4. Roll is zero unless `roll` is enabled.
Defaults (`sensitivity = rotationSpeed = translationSpeed = 1`, dead zone 0.04, object mode, roll off, no inversion) reproduce today's output exactly — covered by a unit test comparing against the current formulas.

Mouse: `MouseSettings { orbitButton, invertWheel, zoomToCursor, orbitSpeed }`; `ViewportItem` maps buttons and wheel accordingly (small logic, tested through a pure helper `mouseActionFor(button, modifiers, settings)`).

### Value ranges

| Setting | Range | Default |
|---|---|---|
| SpaceMouse sensitivity | 0.1 – 5.0 | 1.0 |
| translation / rotation speed | 0.1 – 5.0 | 1.0 |
| dead zone | 0.0 – 0.5 | 0.04 |
| orbit speed (mouse) | 0.1 – 5.0 | 1.0 |

Sliders use a logarithmic mapping for the 0.1 – 5.0 factors (1.0 sits slightly right of the middle, at ~59 %); the dead zone slider is linear.

### Storage
- `QSettings` in native format and location (`QSettings::NativeFormat`, organization/application "ResinForge"); with `--config <file>` an INI file at that path.
- Keys: `spacemouse/mode` (`object`|`camera`), `spacemouse/roll`, `spacemouse/invert/{tx,ty,tz,rx,ry,rz}`, `spacemouse/sensitivity`, `spacemouse/translationSpeed`, `spacemouse/rotationSpeed`, `spacemouse/deadZone`, `mouse/orbitButton` (`left`|`middle`), `mouse/invertWheel`, `mouse/zoomToCursor`, `mouse/orbitSpeed`, `meta/schemaVersion = 1`.
- Enums stored as strings (readable, robust to reordering). Unknown strings → default. Numbers parsed with `toDouble(&ok)`; `!ok` → default; then `clamp()`.
- Save writes only our keys (`QSettings::setValue`), so unknown keys stay untouched (spec: settings from a newer version). Writes happen on Apply/OK (followed by `sync()`).

### Preview, Apply and Cancel
*Changed after the first hands-on review (user request):* edits no longer persist immediately. `Preferences` keeps the current values (used by the viewport, so changes are felt at once) and the last applied values. `apply()` saves the current values; `revert()` restores the applied ones; `dirty` enables the Apply button. The window's `onClosing` calls `revert()`, so Cancel, Esc and the close button all discard unsaved edits; OK calls `apply()` before closing. *Alternative considered:* applying only on Apply (no preview) — rejected because tuning a SpaceMouse needs immediate feedback.

### Live application and threading
`Preferences` lives on the GUI thread; `ViewportItem` connects to `Preferences::changed` and copies the structs (a few dozen bytes) — no locking needed since both live on the GUI thread and the render thread never reads settings. Slider drags generate many change notifications; each one is a cheap struct copy and nothing is written until Apply/OK.

### UI
`PreferencesWindow.qml`: a non-modal `Window` (spec: main window stays usable) with a `ListView` of sections and a `StackLayout` of pages; Fusion style as the main window. Opening it again raises the existing instance. Shortcut `Ctrl+,` (Qt maps Ctrl to Cmd on macOS). *Implementation note:* `StandardKey.Preferences` was not used because Qt maps it to `Ctrl+Shift+,` on KDE and to nothing on Windows. The menu item lives under *Edit*; the Qt Quick Controls `MenuBar` is not native, so on macOS it is not moved to the application menu — acceptable until native menus are introduced.

SpaceMouse page: mode (two radio buttons with a one-line explanation), roll checkbox, sensitivity / translation / rotation sliders with numeric value, dead zone slider, a 3×2 grid of invert checkboxes (Pan X, Pan Y, Zoom, Tilt, Twist, Roll) and a **live axis indicator**: six small bars showing the current raw deflection with the dead-zone band marked, so the user sees what the device sends while tuning. If no SpaceMouse is connected, the page shows a short note and stays editable.

Mouse page: orbit button combo box, invert wheel and zoom-to-cursor checkboxes, orbit speed slider.

### Tests
- core: `mapSpaceMouse` — defaults equal legacy formulas; camera mode negates; single-axis inversion; dead zone; roll gating; scaling by sensitivity/speeds. `mouseActionFor` — button mapping for both orbit settings.
- settings: round-trip; corrupt values → defaults; out-of-range → clamped; unknown keys preserved; unknown enum string → default; `--config` path used (store constructed with explicit file).
- GUI smoke (CI): every GUI test passes an isolated `--config` file. `gui.prefs` seeds that file with an unknown key and an out-of-range value, runs the dev option `--self-test-preferences <png>` (opens the window, applies one change and reverts another through the Preferences interface, screenshots the window) and checks the screenshot, the applied change, the reverted one and the preserved unknown key. `gui.zoom-center` starts with `zoomToCursor=false` and expects the zoom self-test to make no picks — it proves settings actually reach the viewport (a wiring bug found in the first review went unnoticed by persistence-only tests).

## Risks / Trade-offs

- [macOS menu placement differs] → Preferences stays in the *Edit* menu of the in-window menu bar for now; revisit with native menus.
- [Live axis indicator causes continuous repaints] → it updates only while motion events arrive; no timers. The viewport publishes raw axes on every motion event even when unfocused (the main window does not move then), so the indicator works while the Preferences window has focus.
