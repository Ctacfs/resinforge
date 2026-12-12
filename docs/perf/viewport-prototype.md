# Viewport prototype — performance validation

Date: 2026-12-05. Change: `add-viewport-prototype`.

## Setup

- Reference machine: Ryzen 5 7500F (6C/12T), 32 GB RAM, RTX 3080 (NVIDIA 620.70), KDE Plasma on Wayland, 60 Hz display.
- Qt 6.12.0, native Wayland platform plugin, `RelWithDebInfo` build, MSAA 4x.
- Window ~1680×1080 physical pixels.
- Models: synthetic UV spheres from `resintinker_genmesh`; a real sculpted model (`leaf_mug.stl`, 8,295,424 triangles, 415 MB, not in the repo).
- Measured with `resintinker --bench-orbit 6 <model>` (continuous orbit, one step per frame).

## Results

| Model | Triangles | Backend | Load → first frame | FPS (orbit) | Frame time median / p99 |
|---|---:|---|---:|---:|---|
| sphere | 1,000,000 | OpenGL | 127 ms | 60.1 | 16.69 / 18.04 ms |
| sphere | 2,005,056 | OpenGL | 122 ms | 60.1 | 16.69 / 17.79 ms |
| sphere | 1,000,000 | Vulkan | 260 ms | 60.1 | 16.69 / 17.55 ms |
| sphere | 2,005,056 | Vulkan | 305 ms | 60.1 | 16.70 / 17.74 ms |
| leaf_mug | 8,295,424 | OpenGL | 250 ms | 60.1 | 16.69 / 17.45 ms |
| leaf_mug | 8,295,424 | Vulkan | 248 ms | 60.2 | 16.68 / 17.11 ms |

- `readStl` alone, 1M triangles (page cache warm): **26 ms** (`StlPerf.ReadOneMillionTriangleBinary`, release).
- Max frame time in every run was ~50 ms once — the first frame of the benchmark, not repeated stutter.
- FPS is capped by vsync at the 60 Hz refresh rate; GPU headroom beyond that was not measured.

## Idle

With a model loaded and no interaction, `QSG_RENDER_TIMING=1` shows frames only during startup and loading
(~30 frames in the first second, mostly the loading spinner) and then none, apart from sporadic frames
caused by pointer hover or window focus changes.

## Against the targets

| Target | Result |
|---|---|
| 1M-triangle binary STL displayed ≤ 1 s | ✅ 127 ms (OpenGL), 260 ms (Vulkan) |
| ≥ 60 FPS orbiting a 2M-triangle model | ✅ 60 FPS (display limit) on both backends, even at 8.3M triangles |
| No frames when idle | ✅ |

## Default backend

Both backends meet the targets. Qt's default on Linux (OpenGL) loads large models faster (the buffer
upload path is cheaper); Vulkan shows a slightly tighter p99. **Decision: keep Qt's platform default**,
no override in code; `QSG_RHI_BACKEND` remains available for comparison.

## Go / no-go

Hands-on review by the user on KDE Wayland (2026-12-05): mouse navigation, SpaceMouse motion and buttons,
spacenavd reconnect, drag-and-drop and error handling all work. **Decision: GO — continue with C++ / Qt.**

Follow-ups from the review:
- SpaceMouse: the current mapping is "object mode" (the scene follows the cap) with roll disabled
  (like Blender's Lock Horizon). The user's Blender setup works in "camera mode" (the cap moves the
  camera), which inverts every axis. Kept as is for now; a dedicated SpaceMouse settings section with an
  object/camera mode switch, per-axis inversion and sensitivity comes in a separate change.
- Model units: imported models are assumed to be in millimeters; models exported in inches show up tiny.
  Unit selection / scaling on import is a future change.
