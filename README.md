# ResinForge

[![CI](https://github.com/Ctacfs/resinforge/actions/workflows/ci.yml/badge.svg)](https://github.com/Ctacfs/resinforge/actions/workflows/ci.yml)

A fast, no-nonsense, open-source slicer for MSLA resin 3D printers.

> Status: early development. Not usable yet.

## Goals

- **Fast and responsive.** The interface never freezes; slicing and hollowing run in the background.
- **No bloat.** No ads, no accounts, no cloud lock-in. Works fully offline.
  Any future online features (e.g. a resin database) are opt-in and off by default.
- **3D mouse support** (3Dconnexion SpaceMouse) out of the box.
- **Hollowing with drain holes**, manual supports, anti-aliased slicing.
- **Cross-platform:** Linux (native Wayland), Windows, macOS.
- Works alongside [UVtools](https://github.com/sn4k3/UVtools): one click to open the sliced file there.

First supported printer: Anycubic Photon Mono 4K. More printers with open formats will follow.

## Building

Requirements: CMake ≥ 3.24, Ninja, a C++20 compiler, Qt ≥ 6.7 (with Qt Quick, Qt Shader Tools and,
on Linux, Qt Wayland). Optional: libspnav + spacenavd for SpaceMouse support on Linux.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
build/release/src/app/resinforge path/to/model.stl
```

On Arch Linux: `pacman -S cmake ninja qt6-base qt6-declarative qt6-shadertools qt6-wayland gtest libspnav spacenavd`.

## Controls

| Action | Mouse | SpaceMouse |
|---|---|---|
| Orbit | left drag | tilt / twist the cap |
| Pan | middle or right drag (or Shift + left) | slide the cap |
| Zoom | wheel (towards the cursor) | push / pull the cap |
| Fit to view | `F` | button 1 |
| Reset view | `Home` | button 2 |
| Performance overlay | `F12` | |
| Preferences | `Ctrl+,` | |

Navigation is configurable in *Edit → Preferences…*: SpaceMouse mode (object / camera), roll,
per-axis inversion, speeds and dead zone (with a live view of the device input), and for the mouse
the orbit button, wheel direction, zoom to cursor and orbit speed. The defaults are shown above.

## Settings

Changes are previewed immediately; OK or Apply saves them (Cancel reverts) to the platform's standard location
(Linux: `~/.config/ResinForge/ResinForge.conf`, macOS: `~/Library/Preferences/`, Windows: the
registry under `HKEY_CURRENT_USER\Software\ResinForge`). Use `--config <file>` to work with a separate
settings file instead. Invalid values fall back to defaults; settings never leave your machine.

## License

[AGPL-3.0-or-later](LICENSE).
