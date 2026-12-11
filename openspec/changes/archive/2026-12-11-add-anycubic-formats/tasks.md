# Tasks

## 1. Format registry

- [x] 1.1 `formats/registry.hpp/.cpp`: `FormatInfo`, `ExportRequest`, `FormatWriter`, `outputFormats()`, `findFormat()`,
      `writerFor()`, `versionFor()`; `knownOutputFormats()` delegates to it; unit tests (lookup, default version,
      unknown id)
- [x] 1.2 Anycubic writer behind `FormatWriter` (preview made inside the writer); `SliceController` export and blocker
      through the registry ("cannot be written yet" message); existing `.pwma` tests and `gui.slice` unchanged and green

## 2. Anycubic binary family

- [x] 2.1 Machine table for the 18 extensions with versions and defaults; machine table per extension (name, display,
      Z, resolution, pixel size, `MaxFileVersion`); round-trip tests for every extension at its default version
- [x] 2.2 Version 517: header length 92, 9 tables, software and model tables (lit-area bounds), `PropertyFields` 7;
      reader support; tests (tables present, bounds match the slice)
- [x] 2.3 Version 518: header length 96, 11 tables, machine table 224 bytes, `PropertyFields` 15, sub-layer
      definitions, 330 × 190 second preview; reader support; tests (300 layers: 300 sub-layers matching, preview size)
- [x] 2.4 Compare field by field with files written by UVtools from the same layers (UVtools CLI if available, otherwise
      sample files in `test_models/`), fix differences; export benchmark for 1000 M5s layers (≤ 12 s) next to the
      Mono 4K one

## 3. Printer profiles

- [x] 3.1 `PrinterProfile::formatVersion` (JSON `formatVersion`, equality, validation against the registry, project
      checksum and diff "file version"); settings and project tests
- [x] 3.2 Built-in profiles for the 19 printers (table from UVtools' INIs, credited), ids, experimental flag, Mono 4K
      stays default; store test (count, ids, Mono 4K default, values of two printers)
- [x] 3.3 PrusaSlicer import reads `FILEFORMAT_*` / `FILEVERSION_*` from `printer_notes`; test with a UVtools-style
      Mono 2 INI (format `pm3n`, version 517, not defaulted)
- [x] 3.4 Printer manager: format list with printer names, "File version" combo (Default (N) + versions), experimental
      tag in the drop-down and the manager; Slice panel "<ext> v<version>" (+ experimental); extend `gui.printers`
      (version combo, invalid version refused, experimental tag) and `gui.slice` (export as `.pm5s` read back as 518)

## 4. Verification and docs

- [x] 4.1 Both full suites locally (release and dev)
- [x] 4.2 README (supported printers, experimental), CLAUDE.md layout (registry), `docs/formats/anycubic.md` (versions
      517/518 tables)
- [x] 4.3 Manual check by the user: Mono 4K export prints as before; `.pwmb`, `.pm3n`, `.pm5s` exports open in UVtools
      with the right printer

## 5. Found in the manual check

- [x] 5.1 Slicing drops top layers without a pixel at 1/16 coverage (a pointed top came out as an empty last layer)
- [x] 5.2 Printer drop-down grouped by vendor with profile names, as wide as its longest entry and growing to the left;
  resizable profile list in the printer manager
