# Tasks

## 1. Project skeleton

- [x] 1.1 Create top-level `CMakeLists.txt`, `CMakePresets.json` (`dev` with ASan/UBSan, `release`), `.clang-format`, `.editorconfig`; verify `cmake --preset dev && cmake --build --preset dev` succeeds on an empty app target
- [x] 1.2 Add `src/core`, `src/input`, `src/app`, `tests/core` targets with placeholder sources and GoogleTest wiring (system package, FetchContent fallback); verify `ctest --preset dev` runs one passing test
- [x] 1.3 Fill in the Build section of `CLAUDE.md` and a "Building" section in `README.md`; verify the documented commands work from a clean checkout

## 2. Core: mesh and STL reader

- [x] 2.1 Implement the mesh type (triangle soup + bounding box) and the result/error type; verify with unit tests for bounds computation
- [x] 2.2 Implement binary STL reading with size-based format detection; verify unit tests for valid file, header starting with "solid", truncated file, zero triangles
- [x] 2.3 Implement ASCII STL reading with `std::from_chars`; verify unit tests comparing ASCII and binary versions of the same geometry, plus malformed input
- [x] 2.4 Add a test-side generator for large meshes and a timing test for reading a 1M-triangle binary STL; verify it reports ≤ 300 ms in release on the reference machine

## 3. Application window and loading

- [x] 3.1 Create the Qt Quick application (`main.cpp`, `Main.qml`) with a menu/toolbar "Open" action (Ctrl+O), file dialog, drag-and-drop and a non-modal error banner; verify the window starts natively on Wayland (`QT_QPA_PLATFORM` reports `wayland`)
- [x] 3.2 Implement background loading via `QtConcurrent` + `QFutureWatcher` with a generation counter and a loading indicator; verify by opening a large file while orbiting — the view keeps responding, and opening a broken file keeps the previous model

## 4. Viewport rendering

- [x] 4.1 Implement the `QQuickRhiItem` viewport with a renderer, build-time compiled shaders and flat shading via derivatives; verify a loaded model renders correctly on both `QSG_RHI_BACKEND=vulkan` and `opengl`
- [x] 4.2 Draw the Photon Mono 4K build plate (134.4 × 84 mm) with grid and printable-area outline, and the empty-scene hint; verify visually against the plate dimensions
- [x] 4.3 Implement the orbit camera: orbit, pan, wheel zoom, fit-to-view, near/far from scene bounds; verify interactively and with unit tests for the camera math in core
- [x] 4.4 Implement zoom-to-cursor via single-pixel depth readback with plate-plane fallback; verify the point under the cursor stays fixed while zooming
- [x] 4.5 Implement the redraw-on-change policy and the F12 performance overlay (frame time, FPS, triangles, load time); verify the frame counter does not increase while idle

## 5. SpaceMouse

- [x] 5.1 Define the platform-neutral SpaceMouse interface and the null backend in `src/input`; verify the app builds and runs with libspnav disabled at configure time
- [x] 5.2 Implement the libspnav backend (native socket, `QSocketNotifier`, 3 s reconnect timer); verify axis and button events are logged with the device connected, and reconnect works after `systemctl restart spacenavd`
- [x] 5.3 Integrate per-frame motion integration with dead zone, focus check, and button mapping (fit / reset view); verify smooth rotation, no drift on release, no motion when the window is unfocused

## 6. Validation of the stack

- [x] 6.1 Measure on the reference machine: 1M-triangle load time, FPS orbiting a 2M-triangle model on Vulkan and OpenGL, idle frame count; record results and the chosen default RHI backend in `docs/perf/viewport-prototype.md`
- [x] 6.2 Hands-on review with the user (mouse + SpaceMouse feel on KDE Wayland); record the go / no-go decision for the C++/Qt stack in the same document
