# Design

## Context

`core/slicer` produces `SliceResult` (RLE greyscale layers, pixel (0,0) at min X / min Y, no mirroring);
`core/printstats` computes volume and time; the resin profile holds all header values. UVtools
(`UVtools.Core/FileFormats/AnycubicFile.cs`, AGPL-3.0) is the reference implementation of the Anycubic
container; PWMA is versions 515/516 with the "PW0" 4-bit RLE.

## Decisions

### D1. Port, don't reinvent
The table layouts (field order, sizes, padding, section marks `HEADER`, `PREVIEW`, `LAYERDEF`, `EXTRA`,
`MACHINE`; 12-byte marks + table length), the RLE4 codec and its CRC are ported field by field from
UVtools, with a header comment crediting the file and commit. A `docs/formats/anycubic.md` table lists every
field we write and its source value. Little-endian, written through a small `BinaryWriter` over
`std::vector<uint8_t>` with explicit widths (no struct memcpy, no packing pragmas).

### D2. Writer API (Qt-free)
`core/formats/anycubic.hpp`:
`struct AnycubicJob { const SliceResult&; ResinProfile resin; PrinterProfile printer; PrintStats stats;
Rgb565Image preview; uint32_t version = 516; }` →
`std::optional<std::string> writeAnycubic(const AnycubicJob&, std::ostream&, SliceProgress*, stop_token)`
(error text or nullopt). Layer images are encoded in parallel (thread pool, one buffer per layer), then
written in order; addresses are known after encoding. `readAnycubic(std::istream&)` parses the same tables
and decodes layers to 8-bit (value × 17).

### D3. Machine table
`anycubicMachine("pwma")` → name "Photon Mono 4K", default/allowed versions {515, 516}, resolution
3840 × 2400, display 134.40 × 84 mm, height 165 mm (UVtools' values). The printer profile's geometry wins
for the image; the machine entry supplies name and versions. Unknown extension → unsupported.

### D4. Mirroring / orientation
Applied while encoding each layer: decode the RLE layer into a row buffer, emit rows (and pixels) in the
mirrored/rotated order. Portrait orientation (rotate 90°) swaps width/height and needs the full image; it is
done per layer in the worker. Default Mono 4K: landscape, no mirror (as UVtools writes it for this printer).

### D5. Preview
The app renders the plate top-down at 224 × 168 (`QQuickItem::grabToImage` of a hidden orthographic
viewport is heavy; instead composite the sliced layers: max-projection of all layers scaled down, tinted
like UVtools' previews). It needs no GPU and works headless. Encoded as RGB565 in the core.

### D6. Export job
`SliceController::exportFile(url)`: snapshot of result/resin/printer/stats → worker writes to
`<file>.part`, renames on success (QSaveFile semantics, but the core writes to an `std::ofstream`), deletes
on cancel/error. Progress reuses the 50 ms poll.

### D7. Unsupported formats
`knownOutputFormats()` = {"pwma"}. A profile with another format still loads (validation only requires a
non-empty value); the export button shows the reason. User files are never rewritten.

## Risks / Trade-offs

- **Binary correctness without the device in CI**: the round-trip test only proves self-consistency.
  Mitigation: field-by-field port with the reference values, a golden-header unit test against values
  computed from UVtools' code, and a manual check: open the file in UVtools and print a small test.
- **16 grey levels**: AA ×8 gives 8-bit coverage that is quantized to 16 levels; this is what the printer
  supports.
- **Version 515 vs 516**: 516 adds the extra/machine tables (per-group lift values). If the printer firmware
  rejects 516, 515 is selectable (advanced option in the printer profile `extra` for now).
