## 1. Core

- [ ] 1.1 `PrinterProfile::unsupportedResinFields` (equality, JSON in the profile store, INI extension line), built-in Mono 4K
- [ ] 1.2 Fallback table and `printerAdjusted(resin, printer)`; statistics use it
- [ ] 1.3 Tests: JSON round trip and missing key, estimate with the fallback (spec example)

## 2. App

- [ ] 2.1 `PrinterController`: unsupported list of the current printer and of the edited profile
- [ ] 2.2 `SlicePanel.qml`: disabled rows with the tooltip
- [ ] 2.3 `PrinterManager.qml`: checklist (read-only for built-in)

## 3. Tests and docs

- [ ] 3.1 Self-tests: resins (disabled field with tooltip on the Mono 4K, enabled on a printer without it, estimate), printers (checklist edit + save)
- [ ] 3.2 README, CLAUDE.md, `docs/formats/anycubic.md` (single wait time)
- [ ] 3.3 Manual check by the user
