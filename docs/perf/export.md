# Export performance

Reference machine: Ryzen 5 7500F, release build. Benchmark: `resintinker_core_tests --gtest_filter=AnycubicPerf.*`
(1 M-triangle sphere Ø 50 mm, 1000 layers, Mono 4K, AA ×4, `.pwma` v516, including the preview).

| Date | Time | File size | Budget |
|---|---|---|---|
| 2026-12-06 | 0.03 s | 10.0 MB | ≤ 3 s |

Layers are encoded straight from their RLE runs (no full-image decode) in parallel; rows are emitted in the
file's order (row flip / column mirror) per run.
