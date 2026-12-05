# Proposal

## Why

Navigation feel is personal: in the hands-on review the SpaceMouse felt inverted on every axis because the user's Blender works in "camera" mode while ResinForge uses "object" mode, and there was no way to change it. Tuning constants in code is not an option for users. ResinForge needs a preferences window, starting with the SpaceMouse and mouse navigation, and a persistence layer that later features (printer profiles, units, appearance) can reuse.

## What Changes

- New **Preferences window** (menu *Edit → Preferences…*, `Ctrl+,`; macOS: application menu, `Cmd+,`) with a section list on the left. Changes are previewed immediately; OK / Apply save them, Cancel (or closing the window) reverts them. Each section has "Restore defaults".
- Settings persist across restarts in the platform's standard location, survive corrupt or out-of-range values (fall back to defaults), and keep unknown keys from newer versions.
- **SpaceMouse section:** navigation mode (object / camera), roll on/off (default off), per-axis inversion for all six axes, overall sensitivity plus separate translation and rotation speed, dead zone, and a live axis indicator for tuning.
- **Mouse section:** which button orbits (left / middle; the other one and the right button pan), invert wheel zoom direction, zoom to cursor on/off (off = zoom towards the view center), orbit speed.
- A `--config <file>` command-line option to use a separate settings file (isolation for tests and for trying settings without touching the user's own).
- Defaults keep today's behavior, so nothing changes for users until they change a setting.

## Non-goals

- Model units on import — separate change; agreed behavior for it: a default-units setting plus an unobtrusive "looks like inches — scale ×25.4?" hint for suspiciously small models.
- Appearance settings (colors, MSAA, build-volume display), printer profiles, keyboard shortcut editing.
- SpaceMouse button remapping (buttons stay: 1 = fit to view, 2 = reset view).
- Import/export of settings files, settings sync, any network access.

## Capabilities

### New Capabilities
- `preferences`: the preferences window, live application of changes, persistence, robustness of stored settings, the `--config` option.

### Modified Capabilities
- `spacemouse-input`: requirement "SpaceMouse navigation" becomes configurable (mode, roll, inversion, sensitivity, dead zone); defaults unchanged.
- `viewport`: requirement "Mouse navigation" becomes configurable (orbit button, wheel direction, zoom to cursor, orbit speed); defaults unchanged.

## Impact

- New: `src/settings` library (Qt Core: load/save/validate settings), QML preferences window, core navigation-mapping functions with unit tests.
- Changed: `ViewportItem` reads navigation parameters from settings instead of constants; `main.cpp` (`--config`).
- Storage: `QSettings` native format/location (Linux: `~/.config/ResinForge/ResinForge.conf`).
- Networking: none.
