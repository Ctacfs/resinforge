# Proposal

## Why

ResinForge's main promise is a responsive interface with first-class 3D mouse support, and the stack (C++ / Qt 6 Quick / QRhi) has been chosen but not proven. Before investing in slicing, supports and hollowing, we need a minimal application that loads a real model and lets the user navigate it smoothly with a regular mouse and a SpaceMouse on the primary platform (KDE Plasma, native Wayland, NVIDIA). If this does not feel right, the stack can still be changed cheaply.

## What Changes

- Create the project skeleton: CMake build, source layout (`core`, `input`, `app`), unit test target, build instructions in `CLAUDE.md` and `README.md`.
- Add a GUI-independent core library with a triangle mesh representation and an STL reader (binary and ASCII).
- Add a Qt Quick application window with a 3D viewport that renders the loaded model and the build plate of the Anycubic Photon Mono 4K.
- Load models via an "Open" action and drag-and-drop; loading runs in the background and never freezes the UI.
- Mouse navigation: orbit, pan, zoom (to cursor), fit-to-view.
- SpaceMouse navigation through spacenavd (Linux); the app works normally when no device or daemon is present.
- A toggleable performance overlay (frame time, FPS, triangle count, load time) to check the performance targets.

## Non-goals

- Slicing, supports, hollowing, file export, "Open in UVtools" — later changes.
- Model transforms (move/rotate/scale on the plate), multiple models, selection.
- OBJ / 3MF import.
- Windows / macOS 3D mouse backends (the input layer is designed for them, not implemented).
- CI, packaging and releases — a separate follow-up change right after this one.
- Final visual design of the UI; the window is intentionally bare.

## Capabilities

### New Capabilities
- `model-import`: loading triangle meshes from STL files into the scene, including error handling and background loading.
- `viewport`: 3D display of the build plate and models, mouse navigation, performance overlay.
- `spacemouse-input`: navigating the viewport with a 3Dconnexion SpaceMouse.

### Modified Capabilities
- none

## Impact

- New code: `src/core`, `src/input`, `src/app`, `tests/core`, root `CMakeLists.txt`.
- Dependencies: Qt 6 (Core, Gui, Quick, ShaderTools), libspnav (optional at build time), Catch2 v3 for tests.
- Networking: none. The application makes no network calls.
