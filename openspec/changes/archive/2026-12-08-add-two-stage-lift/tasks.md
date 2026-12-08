## 1. Core

- [x] 1.1 `ResinProfile`: two-stage lift and retract fields (field table, validation, defaults for old files)
- [x] 1.2 `PrinterProfile`: unsupported options as a map key → replacement (JSON object + old array, INI line); Mono 4K entries; `printerAdjusted` from the profile; suggestion table for the manager only
- [x] 1.3 Print time: two-stage movement (one stage unchanged)
- [x] 1.4 `.pwma` writer/reader: EXTRA table with both stages, advanced mode flag, total lift height; 515 fallback
- [x] 1.5 Tests: times (spec examples, one stage = today, Mono 4K mirroring), old resin and printer files, `.pwma` round trip

## 2. App

- [x] 2.1 Slice panel: new rows, Motion section removed, dimmed Lift speed 2, tooltip replacement from the profile
- [x] 2.2 Printer manager: "uses instead" choice per ticked option (pre-filled), saved with the profile

## 3. Tests and docs

- [x] 3.1 Self-tests: new fields, manager replacement and tooltip, two-stage export read back
- [x] 3.2 README, CLAUDE.md, `docs/formats/anycubic.md`
- [x] 3.3 Manual check by the user (UI and estimate checked; two-stage behaviour on the printer is checked in the real print test)
