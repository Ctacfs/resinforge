# Design

## Context

- `src/core/formats/anycubic.{hpp,cpp}` (757 lines) writes and reads versions 515/516 for one machine (`pwma`):
  `machineFor()` holds a one-entry table, `ExportInput.version` defaults to 516, the reader rejects other versions.
- `SliceController::exportBlocker()`/`exportFile()` call `core::anycubic::machineFor/write/makePreview` directly; the
  blocker message tells the user to pick `pwma`.
- `core::knownOutputFormats()` returns `{"pwma"}`; it feeds the printer manager's selector and PrusaSlicer import
  (`sla_archive_format` is accepted only when known).
- The printer profile has `outputFormat` but no version; built-ins are one entry in `PrinterTraits::builtins()`
  (`core::photonMono4K()`).
- UVtools (`AnycubicFile.cs`, AGPL-3.0) is the reference: versions per extension in `GetAvailableVersionsForExtension`,
  table counts 5/8/9/11, header length 80/84/92/96, machine table 156/224 bytes with `PropertyFields` 1/7/15, model and
  software tables from 517, `SUBIMGS` and `PREVIEW2` (330 × 190 RGB565) from 518. Printer data comes from UVtools'
  `PrusaSlicer/printer/Anycubic *.ini` (resolution, display size, height, mirror X, `FILEFORMAT_*`, `FILEVERSION_*`).

## Goals / Non-Goals

**Goals:**
- One registry that every caller uses; a new format of an existing family is one table entry, a new family one writer.
- Byte-compatible Anycubic files for 18 extensions and versions 515–518, verified by round trips and UVtools.
- Built-in profiles for 19 printers, clearly experimental.

**Non-Goals:**
- Anycubic ZIP family, version 1 / PWS, other vendors, external plugins (see proposal).
- Runtime-loadable formats: the registry is compiled in.

## Decisions

1. **Registry shape (core, Qt-free).** `formats/registry.hpp`:
   ```cpp
   struct FormatInfo { std::string_view id, name, family; std::vector<std::uint32_t> versions; std::uint32_t defaultVersion; };
   struct ExportRequest { const SliceResult* layers; ResinProfile resin; PrinterProfile printer; PrintStats stats; std::uint32_t version; };
   class FormatWriter { public: virtual ~FormatWriter() = default;
       virtual std::optional<std::string> write(const FormatInfo&, const ExportRequest&, std::vector<std::uint8_t>& out,
                                                SliceProgress*, std::stop_token) const = 0; };
   const std::vector<FormatInfo>& outputFormats();
   const FormatInfo* findFormat(std::string_view id);
   const FormatWriter& writerFor(const FormatInfo&);
   std::uint32_t versionFor(const FormatInfo&, const PrinterProfile&); // profile's version or the default
   ```
   The writer makes its own previews (formats differ in preview sizes), so `ExportRequest` carries no images.
   Alternative considered: a free function per family selected by a `switch` on the family name — rejected, the switch
   would spread to export, validation and import. `knownOutputFormats()` stays as a thin wrapper over the registry so
   existing callers keep working.

2. **Anycubic machine table** (`anycubic.cpp`): one row per extension with the machine name written into the machine
   table, the versions and the default (the table in the file-export spec). `pwmb` is shared by Mono X 6K and M3 Plus;
   the machine name is "Photon Mono X 6K" as in UVtools. The machine table's `MaxFileVersion` is the newest version of
   the extension, as UVtools writes it.

3. **Versions 517/518 in the writer.** Same streaming layout as today (layer definitions reserved, layer data written,
   then addresses patched):
   - 517: after the machine table, the software table (UVtools' defaults: software name/version strings and the
     operating system field as UVtools fills them) and the model table (lit-area bounds from the slice result,
     centered on the plate, `SupportsEnabled = 0`, density 0);
   - 518: the sub-layer definition table is reserved after the model table and filled together with the layer
     definitions; then `PREVIEW2` (330 × 190, same top-down render as the 224 × 168 preview, `BackgroundColor1 = 4293`).
   - Header/machine table lengths, `PropertyFields` and `NumberOfTables` from the version, as UVtools.
   Unknown fields keep UVtools' values; each is commented with the UVtools field name.

4. **Reader** accepts 515–518, parses the new tables and exposes them (`File.software`, `File.model`, `File.subLayers`,
   `File.preview2Size`) for tests; reading stays a test/verification tool (no "open printer file" in the UI).

5. **File version in the printer profile.** `PrinterProfile::formatVersion` (`std::uint32_t`, 0 = default), JSON key
   `formatVersion` (omitted when 0), included in profile equality, project checksums and the profile diff ("file
   version"). Validation: a non-zero version must be in the format's list; an unregistered format is not an error (the
   profile may be meant for a later ResinForge), export is refused instead. Printer manager: a "File version" combo
   with "Default (516)" and the format's versions, shown only for registered formats.

6. **Built-in profiles.** A static table in `printer.cpp` (`builtinPrinters()`) generating `PrinterProfile`s with the
   Mono 4K's unsupported resin options (same container rules: one wait time, no retract distances). Ids
   `builtin:anycubic-<model-slug>`; the Mono 4K keeps `builtin:anycubic-photon-mono-4k` so remembered choices and
   projects stay valid. `PrinterProfile::experimental` is not stored in JSON; it is a property of the built-in entry
   (user profiles never carry it), exposed to QML as a role and shown as a small "experimental" tag.
   Assumption: versions 517/518 do not expose additional resin options in ResinForge (per-layer settings and the newer
   wait-time fields are written as UVtools writes them from the global values), so the unsupported list is the same.

7. **INI import of UVtools notes.** In `prusa_ini.cpp`, after the existing format detection: if the format is still
   defaulted, search `printer_notes` for `FILEFORMAT_([A-Z0-9]+)` and `FILEVERSION_([0-9]+)`, lower-case the format,
   accept it when registered and the version when the format supports it.

8. **Export path.** `SliceController` asks the registry: blocker "The .%1 format cannot be written yet." for an
   unknown id; `exportFile` builds an `ExportRequest` with `versionFor(...)` and runs `writerFor(...).write(...)` in the
   existing export job. The Slice panel shows "<ext> v<version>" next to *Export…*, plus "experimental" for formats
   other than `pwma`.

**Threading:** unchanged — writing runs in the export `std::jthread` with progress and the stop token; preview rendering
moves into the writer and so into that thread too (it was already done there). Registry lookups are constant-time on a
static table and run on the UI thread.

**Performance:** the encoder is unchanged (PW0 per layer, parallel as today). Budgets: 1000 Mono 4K layers ≤ 3 s (as
now), 1000 M5s layers (11520 × 5120, 518) ≤ 12 s, measured by the export benchmark in `tests/core` (skipped on CI as the
other budgets). The extra tables are a few kilobytes; the sub-layer table is 1000 × 24 bytes.

## Risks / Trade-offs

- **No hardware for 18 of 19 printers.** Mitigation: byte-level round trips, comparison with UVtools' output for the
  same layers (field by field through our reader), opening in UVtools; profiles marked experimental; the user's
  friend-printer tests later. A wrong field could make a printer reject the file or print with wrong timing.
- **Mono 4 (`pm4n`) version is unknown**: UVtools lists no version for it and its printer profile has no
  `FILEVERSION_` note. Assumption: 517 like the Mono 2 and M5 (same generation); to be checked against a Photon Workshop
  `.pm4n` file if one can be found, otherwise left marked experimental. Since UVtools accepts every version for it, all
  four are selectable (default 517), so a user can switch the version without a new release.
- **UVtools' unknown fields** (padding, "unknown" values in the 517/518 tables) are copied as constants; if Anycubic's
  firmware checks them differently, files may be refused. Same risk UVtools has, mitigated by following its current
  code.
- **Profile JSON gains a key**: older ResinForge versions ignore and preserve unknown keys (existing rule), so user
  profiles stay readable both ways.
