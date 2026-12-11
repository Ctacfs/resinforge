# Design

## Context

- The registry (`src/core/formats/registry.{hpp,cpp}`) has one family (Anycubic binary) with a writer per family;
  `FormatInfo` holds id, printers, family, versions, default and the experimental flag; export goes through
  `writerFor()`; a printer profile picks the format and an optional version.
- Unsupported resin options live only on the printer profile (`unsupportedResinFields`: key → option used instead);
  `printerAdjusted()` applies them to the resin for the time estimate and export; the Slice panel greys them out.
- Reference: UVtools' `ChituboxFile.cs` (AGPL-3.0). Magic `0x12FD0086` for versions 2–3, `0x12FD0106` for 4–5. The
  header is 28 fields (112 bytes) with addresses of the previews, the layer table, the print parameters and the slicer
  info. ChiTuBox 1.6.3–1.8.x writes version 3, 1.9.0 version 4 (UVtools' `SoftwareVersion` comments).
- The Mars 2 Pro's parameters come from UVtools' `PrusaSlicer/printer/Elegoo Mars 2 Pro.ini` (1620 × 2560 px,
  82.62 × 130.56 mm, 160 mm, mirror X; it uses `FILEVERSION_4`, but the friend's ChiTuBox 1.8.1 writes 3).

## Goals / Non-Goals

**Goals:** byte-compatible CTB 2/3/4 files that UVtools opens without warnings and the Mars 2 Pro prints; a second
family that proves the registry; file-version limits declared next to the format, not copied into each profile.

**Non-Goals:** encrypted CTB, version 5, cbddlp/photon, per-layer settings beyond bottom/normal/transition (see
proposal).

## Decisions

1. **Family "Chitu CTB" in `formats/ctb.{hpp,cpp}`**, same shape as Anycubic: `write(const FormatInfo&, const
   ExportRequest&, out, progress, stop)` streaming the layer data, then patching the table addresses; `read()` for
   tests returns header, print parameters, slicer info, the v4 parameters and decoded layer images. Layout order as
   ChiTuBox/UVtools: header → large preview → small preview → print parameters → slicer info (+ machine name) →
   [v4: disclaimer + reserved + print parameters v4] → layer definitions (v3+: extended layer definitions) → layer
   data.

2. **Layer RLE.** CTB's 7-bit grey RLE: one byte `0x80 | value>>1` with a run length following when the run is > 1
   (1–4 byte length encoding as UVtools' `EncodeCtbImage`); our 8-bit coverage maps to 7 bits by `>> 1` after the
   16-level anti-aliasing quantization the slicer already does, so the round trip compares at 16 levels as for
   Anycubic. Rows run along X of the screen after mirroring and orientation, shared with the Anycubic path
   (`exportImage` helper reused).

3. **Encryption key 0.** The header's `EncryptionKey` is 0: layer data is not XORed. UVtools always picks a random
   key for `.ctb`, so the reference comparison ignores the key and compares decoded layers. If the printer refuses
   key-0 files, the fallback is the seed-based XOR keystream from `ChituboxFile.LayerRleCryptBuffer` (public, a few
   lines); it is behind one function so it can be added without touching the writer's structure. The AES-encrypted
   CTB stays out of the repository.

4. **Per-layer values.** Versions 3–4 write extended layer definitions; ResinForge writes the bottom values for
   bottom layers, the interpolated exposure for transition layers (v4 only: v2/v3 have no transition field, so
   transition layers are an unsupported option there) and the normal values for the rest. `PerLayerSettings` flag: `0x30` for v3, `0x40` for v4, `0` for v2.

5. **Format version limits in the registry.** `FormatInfo` gets
   `std::function<std::map<std::string,std::string>(std::uint32_t version)> unsupportedResinFields` (empty for
   Anycubic). `PrinterProfile::supportsResinField` stays profile-only; a new `effectiveUnsupported(profile)` merges the
   profile's map with the format's for the effective version (profile entries win). `printerAdjusted()`, the Slice
   panel and the printer manager use the effective map. CTB 2/3: `bottomLift2HeightMm`→none, `normalLift2HeightMm`→
   none, `bottomLift2SpeedMmS`→`bottomLiftSpeedMmS`, `normalLift2SpeedMmS`→`normalLiftSpeedMmS`,
   `bottomRetract2HeightMm`/`normalRetract2HeightMm`→none, `retract2SpeedMmS`/`bottomRetract2SpeedMmS`→
   `retractSpeedMmS`, `bottomRetractSpeedMmS`→`retractSpeedMmS`, `transitionLayers`→none. A height "none"
   means the stage is 0 mm (one-stage lift). Alternative: putting them into the built-in profile — rejected, users'
   own CTB profiles would then need the same list by hand and it would be wrong after a version change.

6. **Previews** 400 × 300 and 200 × 125 RGB15 with CTB's preview RLE (repeat flag bit 0x20 in the colour word),
   from the same top-down render as Anycubic's preview.

7. **Built-in Mars 2 Pro** `builtin:elegoo-mars-2-pro`, vendor Elegoo, experimental, `ctb`, version 0 (default 3).
   The printer list groups it under "Elegoo".

## Risks / Trade-offs

- **Firmware may reject key 0** → test on the friend's printer first with a tiny model; fallback in decision 3.
- **Old firmware may not read v4** → default 3 for the Mars 2 Pro; v4 is a manual choice.
- **Field meanings** (light-off vs rest times in v4) are taken from UVtools; a file sliced by the friend's ChiTuBox
  1.8.1 for the same model would confirm the v3 values if available.

## Migration Plan

New family and one built-in; existing profiles unchanged (no format-imposed limits for Anycubic).

## Open Questions

- Does the Mars 2 Pro accept encryption key 0? (printer test)
- Does the friend's firmware read CTB v4? (only matters for two-stage lift)
