## 1. Core

- [x] 1.1 `sliceContours()` (triangle/plane segments, world transform) and `contourArea()` (loops, nonzero rule); tests: cylinder, box with an inner cavity, transformed mesh, perf on 2M triangles
- [x] 1.2 Camera: animated turn to a view direction around the orbit center (slerp), Top with +Y up; tests

## 2. Clip

- [x] 2.1 Shaders and renderer: clip range uniforms, discard, back-face cap color while clipping; which items clip (D1)
- [x] 2.2 Picking through the cut part (rays skip hits outside the clip range): clicks, previews, orbit center, zoom
- [x] 2.3 `LayerRangeSlider.qml`: two handles, layer scale from the resin's layer height, labels, wheel, double-click, reset on file open, hidden without models

## 3. Section under the cursor

- [x] 3.1 Background contour job per hovered layer (cache, cancel), drawn on top as lines, label with area/layer/height; every mode while the switch is on, not while dragging or navigating
- [x] 3.2 View block switch (`view/cursorSection`, on by default)

## 4. View cube

- [x] 4.1 Cube drawn (QML Canvas, orthographic from the camera basis) with the camera's rotation; labels and axis colors
- [x] 4.2 Click regions (6 faces, 12 edges, 8 corners) → animated camera turn

## 5. Tests and docs

- [x] 5.1 `--self-test-viewport-tools`: clip by pixels and cap color, click through the cut part, cursor section area vs the layer contour (analytic areas in the core tests), section switch, cube click turns the camera; orbit benchmark
- [x] 5.2 README, CLAUDE.md
- [x] 5.3 Manual check by the user
