## 1. Core and project file

- [x] 1.1 `core::renderThumbnail` (orthographic default view, z-buffer, Lambert, transparent background, decimation above ~1 M triangles); unit tests and a benchmark (1 M triangles ≤ 150 ms)
- [ ] 1.2 Project file: optional `thumbnail.png` and `summary` written on save; reading them without the models; round trip test

## 2. App

- [ ] 2.1 Recent lists with times (`state/recentProjects` read from the old plain list, `state/recentModels`), up to 30; models recorded when added from disk
- [ ] 2.2 `HomeController`: card lists, details (file info + cached details), background preview jobs (one worker, newest first), cache folder, pruning, Show in folder, Remove from list
- [ ] 2.3 `HomeScreen.qml` / `HomeCard.qml`: three columns, cards, hover details, right-click menu, missing files
- [ ] 2.4 Mode bar: Home button instead of Open…, Home shown on start without a file, Back to the plate, viewport kept

## 3. Tests and docs

- [ ] 3.1 GUI self-test `--self-test-home`: start on Home, cards in order, details, model click adds and switches, Back to the plate (no upload), missing file, Remove from list, previews from the cache
- [ ] 3.2 README, CLAUDE.md
- [ ] 3.3 Full suites
- [ ] 3.4 User check
