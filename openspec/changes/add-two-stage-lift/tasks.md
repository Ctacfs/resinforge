## 1. Core

- [ ] 1.1 `ResinProfile`: two-stage lift and retract fields (field table, validation, defaults for old files)
- [ ] 1.2 `PrinterProfile`: unsupported options as a map key → replacement (JSON object + old array, INI line); Mono 4K entries; `printerAdjusted` from the profile; suggestion table for the manager only
- [ ] 1.3 Print time: two-stage movement (one stage unchanged)
- [ ] 1.4 `.pwma` writer/reader: EXTRA table with both stages, advanced mode flag, total lift height; 515 fallback
- [ ] 1.5 Tests: times (spec examples, one stage = today, Mono 4K mirroring), old resin and printer files, `.pwma` round trip

## 2. App

- [ ] 2.1 Slice panel: new rows, Motion section removed, dimmed Lift speed 2, tooltip replacement from the profile
- [ ] 2.2 Printer manager: "uses instead" choice per ticked option (pre-filled), saved with the profile

## 3. Tests and docs

- [ ] 3.1 Self-tests: new fields, manager replacement and tooltip, two-stage export read back
- [ ] 3.2 README, CLAUDE.md, `docs/formats/anycubic.md`
- [ ] 3.3 Manual check by the user (UVtools shows both stages; later on the printer)
