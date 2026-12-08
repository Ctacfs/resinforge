## 1. Core

- [ ] 1.1 `ResinProfile`: `xyCompensationMm`, `elephantFootMm` (field table, validation, JSON, defaults 0)
- [ ] 1.2 `SliceInput`: per-layer offset (xy, elephant foot, bottom layers); `forResin` fills them
- [ ] 1.3 Rasterizer: capsule band pass (kept horizontal segments), max/min with the fill; hollowed objects compensated before hollowing; skipped at 0
- [ ] 1.4 Tests: cube width ±, hole width, bottom layers only, 0 = identical image; benchmark with compensation

## 2. App

- [ ] 2.1 Slice panel rows (from the field table) and the slice fingerprint (re-slice on edit)

## 3. Tests and docs

- [ ] 3.1 Slice self-test: setting XY compensation re-slices and grows the layer area as expected
- [ ] 3.2 README, CLAUDE.md
- [ ] 3.3 Manual check by the user
