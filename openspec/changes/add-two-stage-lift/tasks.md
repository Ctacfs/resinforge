## 1. Core

- [ ] 1.1 `ResinProfile`: two-stage fields (field table, validation, JSON defaults for old files)
- [ ] 1.2 Print time: two-stage movement (single stage unchanged)
- [ ] 1.3 `.pwma` writer/reader: EXTRA table with both stages, advanced mode flag, total lift height; 515 fallback
- [ ] 1.4 Tests: time (spec example, single-stage equals today), old profile file, `.pwma` round trip of the stages and the flag

## 2. App

- [ ] 2.1 Slice panel: second-stage and retract rows in Bottom/Normal layers, dimmed second-stage speeds while the height is 0

## 3. Tests and docs

- [ ] 3.1 Slice self-test: two-stage values exported and read back
- [ ] 3.2 README, CLAUDE.md, `docs/formats/anycubic.md`
- [ ] 3.3 Manual check by the user (UVtools shows both stages; later on the printer)
