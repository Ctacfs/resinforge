## 1. Core: CTB family

- [x] 1.1 `formats/ctb.{hpp,cpp}`: header, print parameters, slicer info, previews (400 × 300, 200 × 125, CTB preview RLE), layer definitions (v3+: extended), v4 print parameters + disclaimer/reserved block; streaming writer with progress/cancel and address patching; encryption key 0
- [x] 1.2 CTB 7-bit grey layer RLE encoder and decoder (run length encoding as UVtools); mirroring/orientation via the shared export image path
- [x] 1.3 Reader for tests (header, tables, decoded layers); rejects encrypted files with a message
- [x] 1.4 Registry entry `ctb` (family "Chitu CTB", versions 2/3/4, default 3, experimental) and the writer hookup
- [x] 1.5 `FormatInfo::unsupportedResinFields(version)`; `effectiveUnsupported(profile)` merging the profile's map; `printerAdjusted()` and all callers use it; CTB 2/3 list
- [x] 1.6 Built-in `builtin:elegoo-mars-2-pro` (vendor Elegoo, experimental)
- [x] 1.7 Core tests: round trip v2/v3/v4 (values, images at 16 levels), RLE edge cases (long runs, row ends, all-black/all-white), key 0, preview size, format-imposed options per version, profile entry wins, INI import of `FILEFORMAT_CTB` + `FILEVERSION_4`

## 2. App

- [x] 2.1 Slice panel and printer manager use the effective unsupported options (reason "CTB v3 files cannot store this"); update on version change
- [x] 2.2 GUI tests: printers (Mars 2 Pro in the Elegoo group, plate size, greyed fields, version 4 enables them); slice export of `.ctb` and read back

## 3. Docs and checks

- [x] 3.1 `docs/formats/ctb.md` (layout per version, RLE, key 0, credits); README export section; CLAUDE.md layout entry
- [x] 3.2 Compare against UVtools: convert the same slice with UVtoolsCmd to CTB v2/v3/v4 and compare decoded tables and layers
- [x] 3.3 Full suites (release and dev) locally

Follow-up (not part of this change): the first print on the friend's Mars 2 Pro with 0.1.0-alpha.5 (version 3, key 0,
mirroring); if the firmware refuses key 0, apply the XOR keystream when writing (design decision 3).
