## 1. Locate and start

- [ ] 1.1 `ExternalTools`: candidate list (configured path, PATH, AppImage folders, Windows folders), newest AppImage by name, `findUvtools()`; start detached with a file
- [ ] 1.2 Settings `tools/uvtoolsPath` in `SettingsStore`/`Preferences` (empty = automatic)

## 2. Open in UVtools

- [ ] 2.1 `SliceController`: export to a given path without the dialog; remember the last written file with the result fingerprint, printer and resin; reuse it when current and present
- [ ] 2.2 Cache folder `uvtools/`, name from the first model, clash suffixes, keep the newest 10
- [ ] 2.3 Slice panel button next to Export, progress/cancel, "not found" / "could not start" messages with the releases link
- [ ] 2.4 Preferences "External tools" section: path, Browse…, Found/Not found, Test

## 3. Tests and docs

- [ ] 3.1 GUI self-test with a fake UVtools script recording its argument: new result → cache file, already exported → same file, cache limit, not found message, Preferences section
- [ ] 3.2 README, CLAUDE.md
- [ ] 3.3 Full suites
- [ ] 3.4 User check with the real UVtools
