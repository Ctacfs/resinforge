# Design

## Context

Greenfield repository. Motivation and scope: see proposal.md; required behavior: see `specs/`. Toolchain available on the primary dev machine: Qt 6.12 (base, declarative, shadertools, wayland), CMake 4, Ninja, GCC 16, Clang 23, libspnav 1.2 with spacenavd running, GoogleTest 1.18. GPU: RTX 3080 with the proprietary NVIDIA driver under KDE Plasma Wayland.

## Goals / Non-Goals

**Goals:**
- Validate that Qt Quick + QRhi gives smooth, low-latency navigation of multi-million-triangle meshes on native Wayland.
- Establish the module boundaries and build conventions the rest of the project will follow.

**Non-Goals:**
- Reusable scene graph / multi-object scene, picking of individual objects, undo/redo.
- Smooth (vertex-normal) shading and mesh topology (indexed / deduplicated vertices).

## Decisions

### Source layout and targets
```
CMakeLists.txt            # top level, C++20, warnings, options
src/core/   -> resinforge_core   (static lib, NO Qt dependency)
src/input/  -> resinforge_input  (static lib, Qt Core only)
src/app/    -> resinforge        (executable, Qt Quick)
tests/core/ -> resinforge_core_tests (GoogleTest)
```
`core` holding geometry and file formats without Qt keeps it testable, fast to compile, and reusable by a future CLI. *Alternative:* one Qt-based library — rejected, it would leak Qt types into slicing/format code.

### Mesh representation
Non-indexed triangle soup: a contiguous `std::vector<float>` of positions (9 floats per triangle) plus the axis-aligned bounding box. This is exactly what STL stores, loads with one pass and uploads to the GPU with one copy (2M triangles ≈ 72 MB). Normals are derived in the fragment shader from screen-space derivatives (flat shading), so no normal buffer is needed. *Alternative:* indexed mesh with vertex welding — needed later for hollowing/supports, but costs a hash pass on load; deferred to the change that needs topology.

### STL reader
Format detection: a file is binary if `84 + 50 * triangleCount == fileSize`; otherwise it is parsed as ASCII if it starts with `solid`; otherwise an error. This handles binary files whose header begins with "solid". Binary parsing reads the file into memory (or memory-maps it) and copies positions with a tight loop; ASCII parsing uses `std::from_chars`. Errors are returned as a result type (`std::expected`-style) with a human-readable message — no exceptions across module boundaries.

### Rendering: QQuickRhiItem
The viewport is a `QQuickRhiItem` subclass with a renderer living on the Qt Quick render thread. The renderer owns the vertex buffer and pipeline; the item owns camera state and synchronizes it to the renderer in `synchronize()`. Shaders are GLSL 4.40 compiled at build time by `qt_add_shaders` (QShaderBaker) to SPIR-V/GLSL/HLSL/MSL, so the same code works with Vulkan, OpenGL, D3D and Metal backends. The plate is drawn as a thin grid quad with the printable area outlined.

*Alternatives:* Qt Quick 3D — convenient, but its scene/material system gets in the way of custom rendering needed later (layer previews, support editing, section views). Raw `QOpenGLWidget` — ties us to OpenGL and Qt Widgets.

**RHI backend:** use Qt's default for the platform; `QSG_RHI_BACKEND=vulkan|opengl` allows comparison. Both will be measured on the reference machine during this change, and the default is pinned in code if one is clearly better.

### Redraw policy
The item calls `update()` only when camera state changes, a mesh arrives, or SpaceMouse motion is non-zero. With the threaded render loop this means zero frames when idle (spec: Idle scenario).

### Camera
Orbit camera (target point, distance, yaw/pitch as a quaternion to avoid gimbal issues), perspective projection with near/far planes derived from the scene bounds. Zoom-to-cursor: on a wheel event the renderer draws the model once into a 1×1 `R32F` target through a pick matrix centered on the cursor, writing the eye-to-surface distance, and reads that single pixel back asynchronously (1–2 frames later; wheel steps arriving meanwhile are accumulated). If no geometry is under the cursor, it zooms towards the ray's intersection with the plate plane. Reading back a color target avoids depth-buffer readback, which QRhi does not support on all backends.

### Threading model
- **Loading:** `QtConcurrent::run` on the global pool → `core::readStl()` → result delivered to the GUI thread via `QFutureWatcher`. A newer load request discards the result of an older one (generation counter). The mesh is moved (not copied) into the viewport, and the GPU upload happens on the render thread in the next `synchronize()`/`render()`.
- **SpaceMouse:** events read on the GUI thread via `QSocketNotifier` on the spnav fd (non-blocking, no extra thread). Latest axis values are stored; the item integrates them per frame using the frame delta time, so motion speed does not depend on event rate.
- Nothing on the GUI thread takes more than a few milliseconds.

### SpaceMouse input layer
`resinforge_input` exposes a small platform-neutral interface (`SpaceMouseSource`: signals for axis state and buttons, availability flag). The Linux backend uses libspnav's native socket protocol (`spnav_open`, not the X11 mode), so it works on Wayland. If connection fails, a timer retries every 3 s (spec: daemon started later). Focus check: motion is ignored while the window is not active. If libspnav is not found at configure time, a null backend is compiled. Windows/macOS backends implement the same interface later.

Default mapping: tilt/twist → orbit around the target; slide X/Y → pan; push/pull → zoom. Dead zone and sensitivity are constants in this change (settings UI later).

### Tests and dependencies
- GoogleTest via `find_package(GTest)`, with `FetchContent` fallback for platforms without a system package.
- Test data: tiny STL files generated in tests and a few checked-in fixtures (< 100 KB). Large benchmark models are generated on the fly (e.g. a subdivided sphere with N triangles), so no big binaries go into git.
- libspnav: optional (`find_library`), the build works without it.

### Performance targets and measurement
| Target | Measurement |
|---|---|
| 1M-triangle binary STL displayed ≤ 1 s | Load time from file confirmation to first frame with the mesh, shown in the overlay; plus a GoogleTest-based timing test for `readStl` alone (≤ 300 ms on reference, reported, not failing CI) |
| ≥ 60 FPS orbiting a 2M-triangle model | Overlay frame time while orbiting with the SpaceMouse; both Vulkan and OpenGL backends |
| 0 frames when idle | Overlay frame counter does not increase |

### Measurement tooling
The app has development command-line options used to verify the targets repeatably: `--bench-orbit <s>` (continuous orbit, prints load time and frame-time percentiles), `--self-test-zoom` (synthetic wheel events, logs pick results) and `--grab <png>` (screenshot after the model is shown). They are the seed for automated GUI smoke tests in CI.

### Build conventions
C++20 minimum (C++23 features only behind availability checks), `-Wall -Wextra -Wpedantic`, warnings as errors in CI (not locally), CMake presets (`dev` = Debug + ASan/UBSan, `release`), `compile_commands.json` exported for clangd.

## Risks / Trade-offs

- [NVIDIA + Wayland + Vulkan quirks (flicker, vsync)] → compare Vulkan and OpenGL backends; keep the backend switchable.
- [`QQuickRhiItem` is public (Qt 6.7+), but the QRhi API it hands out is semi-public: headers come from `GuiPrivate` and have limited compatibility guarantees across Qt minor versions] → accepted; QRhi usage is confined to `viewportrenderer.cpp`, and distributions build against their own Qt anyway. Re-check on each Qt minor upgrade.
- [Flat shading from derivatives looks faceted on smooth models] → acceptable for the prototype; smooth normals come with the indexed mesh later.
- [Depth readback for zoom-to-cursor may stall the pipeline] → single pixel, only on wheel events; fallback to plate-plane intersection if it proves slow.
- [Stack turns out not to feel right] → that is the purpose of this change; decision is recorded after the measurement tasks.

## Open Questions

- Exact default sensitivity of the SpaceMouse — tuned by feel during implementation.
