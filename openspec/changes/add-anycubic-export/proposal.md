# Proposal

## Why

Slicing now produces layer images, but nothing can be printed yet: the printer needs a file. The reference
printer, the Anycubic Photon Mono 4K, reads `.pwma` files. The built-in profile wrongly says `.pwmb`
(that is the Photon Mono X 6K / M3 Plus); this change fixes it and writes the first printable files.

## What Changes

- **Anycubic file writer** (Qt-free core, ported from UVtools' `AnycubicFile`, AGPL-3.0 like ResinForge):
  the `ANYCUBIC` container (file mark, header, preview, layer definitions, and from version 516 the
  extra/machine tables) with the 4-bit run-length layer encoding (16 grey levels) and its CRC. First target:
  `.pwma` for the Photon Mono 4K, file version 516 (515 selectable). The container code is shared by the
  whole Anycubic family, so other models are later a table entry plus a test.
- **Reader for the same format**, used by round-trip tests (and later to open files).
- **Export in the Slice panel**: *Export…* after slicing (disabled while outdated), a save dialog proposing
  `<model name>.pwma`, writing in a worker with progress; the printer's mirroring and orientation are applied
  at export. A preview image (top-down projection of the sliced layers) is embedded.
- **Built-in Mono 4K profile → `pwma`**; `pwma` becomes the known output format. Profiles with a format
  ResinForge cannot write yet (e.g. a user copy still saying `pwmb`) keep loading, but export explains that
  the format is not supported and how to fix the profile. User files are not rewritten.

## Non-goals

- Other formats (`.pwmb`, `.pwmx`, `.ctb`, `.goo`, SL1 …) — follow-up changes on the same writer.
- "Open in UVtools" button, sending files over the network/USB.
- Opening `.pwma` files in the UI.
- Per-layer exposure/lift overrides (all layers of a group share the resin values).

## Capabilities

### New Capabilities
- `file-export`: printer file export (Anycubic `.pwma`), encoding, preview, header values, export flow.

### Modified Capabilities
- `printer-profiles`: the built-in Mono 4K writes `.pwma`.

## Impact

- `src/core/formats/` (new, Qt-free): `anycubic.hpp/.cpp` writer + reader, RLE4 codec, machine table.
- `src/core/printer.cpp`: built-in format, known formats.
- `src/app`: `SliceController` export job, Slice panel *Export…*, preview rendering.
- Tests: codec, round trip of a sliced model, header values; GUI self-test extended with an export.
- `docs/formats/anycubic.md`: layout notes with the UVtools source reference.
