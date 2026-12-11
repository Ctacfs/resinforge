# Proposal

## Why

The second step of the "other printers" roadmap is Chitu's CTB, the format of most Elegoo, Phrozen, Creality and other
printers with a ChiTu board. The user can test on a friend's Elegoo Mars 2 Pro (ChiTu L V2 board), whose owner slices
with ChiTuBox 1.8.1, which writes CTB file version 3. The format registry from `add-anycubic-formats` makes this a new
format family: one writer and reader, plus a built-in printer profile.

## What Changes

- **CTB family** in the registry (`ctb`, family "Chitu CTB"), file versions 2, 3 and 4, ported from UVtools'
  `ChituboxFile` (AGPL-3.0, credited in the source):
  - header (bed size, layer height, exposure, bottom exposure, light-off delay, bottom layer count, resolution,
    print time, mirroring, PWM), print parameters (lift, retract, volume, weight, cost), slicer info (machine name,
    anti-aliasing, software version), large (400 × 300) and small (200 × 125) previews, layer definitions and layer
    images in CTB's 7-bit grey RLE;
  - version 3 adds per-layer settings (the extended layer definitions with lift, retract, rest times and PWM per
    layer);
  - version 4 adds the second print parameter table (two-stage lift and retract, bottom retract speed, transition
    layers) and the CBD disclaimer and reserved block that ChiTuBox writes from 1.9.0.
- **Layer data without the XOR keystream** (encryption key 0, which the format defines as "not encrypted"), so no
  Chitu-specific obfuscation is needed. If the Mars 2 Pro's firmware refuses key 0, the follow-up is to apply CTB's
  per-layer XOR keystream (a public, seed-based keystream, not the AES encryption of "encrypted CTB"); that is a
  decision for after the printer test.
- **Built-in experimental printer: Elegoo Mars 2 Pro** (1620 × 2560 px, 82.62 × 130.56 mm, 160 mm, mirrored in X,
  `ctb`, default version 3 as ChiTuBox 1.8.1).
- **Options a file version cannot carry**: the registry lists, per format and version, the resin options the file
  cannot store, each with the option used instead (CTB 2/3: no second lift/retract stage, no separate bottom retract
  speed, no transition layers). They are added to the printer profile's own unsupported options, so the Slice panel
  greys them out and the time estimate follows; switching the profile to version 4 enables them.
- **PrusaSlicer INI import** recognises UVtools' `FILEFORMAT_CTB` and `FILEVERSION_n` notes (already generic), so
  UVtools' Elegoo, Phrozen and other CTB printer profiles import with format and version set.

## Non-goals

- Encrypted CTB (ChiTuBox 1.9+ "CTB v4 encrypted" and v5 with AES keys): not in the main repository (decision of
  2026-12-11).
- CTB version 5 (resin parameter table), `.cbddlp` / `.photon` (bit-plane anti-aliasing), the UniFormation GKtwo
  variant.
- Per-layer settings that differ between layers beyond the bottom/normal split and the transition layers that the
  slicer already produces.
- Built-in profiles for other CTB printers: users import them from UVtools' PrusaSlicer profiles or create them in the
  printer manager.
- Reading CTB files as projects (only the read back for tests).
- Network: no network use.

## Capabilities

### New Capabilities
- None.

### Modified Capabilities
- `file-export`: new requirement for CTB files (versions 2–4, layout, encryption key 0, round trip, UVtools check).
- `output-formats`: the unknown-format example no longer uses `ctb`; unsupported options may depend on the file
  version.
- `printer-profiles`: built-in Elegoo Mars 2 Pro (experimental); unsupported resin options per file version.

## Impact

- Core: new `src/core/formats/ctb.{hpp,cpp}` (writer, reader, RLE), registry entry, `printer.*` (built-in Mars 2 Pro,
  unsupported options per version), docs `docs/formats/ctb.md`.
- App: Slice panel unsupported options follow the effective file version; printer manager shows them per version.
- Tests: core round trips for versions 2–4, RLE edge cases, header values against a reference file written by
  UVtools; GUI slice export of a `.ctb` and read back.
- Manual: open the files in UVtools; print a small test on the friend's Mars 2 Pro (version 3).
