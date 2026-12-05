# Transform performance (add-transforms)

Reference machine: Ryzen 5 7500F (6C/12T), 32 GB, RTX 3080, NVIDIA proprietary driver, KDE Wayland.
Release build, 2026-12-05.

| Target | Budget | Measured | How |
|---|---|---|---|
| `transformedBounds` on 2,005,056 triangles (6 M vertices) | ≤ 5 ms | **2.2 ms** (best of 5, 12 threads) | `ctest --preset release -R BoundsPerf` |
| Transform edit → no vertex re-upload | 0 uploads | 0 | `--self-test-transform` (`gui.transform`) |
| Orbit of a 2 M triangle model with the model matrix | ≥ 60 FPS | 60.1 FPS (vsync), median 16.7 ms, p99 18.1 ms | `--bench-orbit 5` on a generated 2 M sphere |
| Load of the 2 M triangle model (unchanged path + placement) | — | 202 ms | same run |

Notes:
- A transform edit changes only the 144-byte mesh uniform buffer; the vertex buffer stays as uploaded.
- Pure moves reuse the cached linear-part bounds, so they cost no vertex pass at all.
- In the Debug + ASan build the bounds pass takes ~90 ms; the timing assertion runs only in optimized,
  non-sanitized builds.
