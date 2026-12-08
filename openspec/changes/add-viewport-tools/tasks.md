## 1. Core

- [ ] 1.1 `sliceContours()` (triangle/plane segments, world transform) and `contourArea()` (loops, nonzero rule); tests: cylinder, box with an inner cavity, transformed mesh, perf on 2M triangles
- [ ] 1.2 Camera: animated turn to a view direction around the orbit center (slerp), Top with +Y up; tests

## 2. Clip

- [ ] 2.1 Shaders and renderer: clip range uniforms, discard, back-face cap color while clipping; which items clip (D1)
- [ ] 2.2 Picking through the cut part (rays skip hits outside the clip range): clicks, previews, orbit center, zoom
- [ ] 2.3 `LayerRangeSlider.qml`: two handles, layer scale from the resin's layer height, labels, wheel, double-click, reset on file open, hidden without models

## 3. Section under the cursor

- [ ] 3.1 Background contour job per hovered layer (cache, cancel), drawn on top as lines, label with area/layer/height; every mode while the switch is on, not while dragging or navigating
- [ ] 3.2 View block switch (`view/cursorSection`, on by default)

## 4. View cube

- [ ] 4.1 Cube drawn by the renderer in a corner viewport with the camera's rotation; labels and axis colors
- [ ] 4.2 Click regions (6 faces, 12 edges, 8 corners) → animated camera turn

## 5. Tests and docs

- [ ] 5.1 `--self-test-viewport-tools`: clip by pixels and cap color, click through the cut part, cursor section area vs analytic, section switch, cube click turns the camera; orbit benchmark with the clip on
- [ ] 5.2 README, CLAUDE.md
- [ ] 5.3 Manual check by the user
