# Transform gizmo performance (add-transform-gizmo)

Reference machine: Ryzen 5 7500F, RTX 3080, KDE Wayland. Release build, 2026-12-06.
Measured with `--self-test-gizmo` on a generated sphere (move along X, cancel, Z ring, uniform scale,
body drag).

| What | Budget | 2 M triangles |
|---|---|---|
| Hover hit test | < 1 ms | 0.016 ms |
| Slowest drag update (rotate / scale, exact bounds) | ≤ 5 ms | 4.4 ms |
| Move drag update (cached bounds) | < 1 ms | well below the rotate/scale figure |
| Vertex uploads during drags | 0 | 0 |

The gizmo itself is ~2–3 k vertices rebuilt per frame while shown; nothing is drawn or computed when hidden.
