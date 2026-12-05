# Multiple models performance (add-multiple-models)

Reference machine: Ryzen 5 7500F (6C/12T), 32 GB, RTX 3080, NVIDIA proprietary driver, KDE Wayland.
Release build, 2026-12-06.

| Target | Budget | Measured | How |
|---|---|---|---|
| Orbit with 20 × 1 M triangles (20 M total) | ≥ 60 FPS | **60.7 FPS** (vsync), median 16.70 ms, p99 16.99 ms, max 18.5 ms | `--copies 20 --bench-orbit 5` on a generated 1 M sphere |
| Duplicate a model | < 16 ms, no mesh copy | **2.2 ms**, 0 new vertex buffers | `--self-test-scene` (`gui.scene`) |
| 50 free-spot searches + arrange of 50 models | negligible | 28 ms total (≈ 0.5 ms per added model) | `ctest -R Layout.TimingFiftyModels` |

Notes:
- Copies share one `Mesh` and one GPU vertex buffer; each model only adds a 256-byte uniform slot.
- Undo snapshots copy the object list (shared mesh pointers), so history memory stays small; meshes of
  deleted models live as long as an undo step references them.
