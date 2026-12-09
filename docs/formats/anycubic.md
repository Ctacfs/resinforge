# Anycubic Photon Workshop files (`.pwma`)

Reference: UVtools `UVtools.Core/FileFormats/AnycubicFile.cs` (AGPL-3.0-or-later). ResinForge's
`src/core/formats/anycubic.cpp` is a field-by-field port of the parts needed to write `.pwma`
(Photon Mono 4K, versions 515/516). Little-endian; strings are zero-padded fixed-length fields.

| Offset / table | Content (what ResinForge writes) |
|---|---|
| File mark | `"ANYCUBIC"` (12), version, table count (515: 5, 516: 8), addresses: header, software (0), preview, colour table, layer definitions, extra (515: = layer data), machine (516 only), layer data. 48 bytes for 515, 52 for 516. |
| `HEADER` | length 80 (515) / 84 (516); pixel size µm (max of X/Y), layer height, normal exposure, light-off delay (normal; the format's only wait, "wait time before cure", used for every layer — no bottom light-off delay, no wait after lift or after cure), bottom exposure, bottom layers (float), normal lift height (total of both stages)/speed (stage 1), retract speed (fast), volume ml, anti-aliasing (1–16), resolution X/Y, weight 0, price 0, currency `"$"` (4), per-layer settings (transition layers > 0), print time s, transition layers, transition type 0, [516: advanced mode, 1 when a second lift stage is used]. |
| `PREVIEW` | length = 28 + data; width 224, `"x"` (4), height 168, RGB565 little-endian top-down preview. |
| Colour table | use-full-greyscale 0, count 16, 16 grey bytes `min((i+1)·255/AA, 255)`, unknown 0. |
| `LAYERDEF` | length 4 + 32·N; N; per layer: data address, data length, lift height, lift speed, exposure (bottom / transition / normal), layer height, non-zero pixels, padding. |
| `EXTRA` (516) | length field 24 (as UVtools); bottom: count 2, lift height 1, lift speed 1, retract speed 2 (slow, the stage-1 stretch near the vat, retracted last), lift height 2, lift speed 2, retract speed 1 (fast); normal: the same with the normal values. Two-stage lifts ("TSMC"); no retract distances: the platform comes back the way it went up (h2 fast, then h1 slowly) — the built-in Mono 4K profile maps "Retract height 2" to the first lift height. |
| `MACHINE` (516) | length 156; name `"Photon Mono 4K"` (96), `"pw0Img"` (16), max AA 16, property fields 1, display width/height mm, machine Z, max file version 516, background 6506241. |
| Layer data | PW0 RLE per layer, no CRC: colour = 8-bit value >> 4; colours 0 and 15 as 2-byte runs (`colour << 12 | length`, length ≤ 4095), colours 1–14 as 1-byte runs (`colour << 4 | length`, length ≤ 15). Runs span rows. Decoded value = colour · 17. |

## Image orientation

As PrusaSlicer's SLA rasters: the file image is the plate seen from above with row 0 at the maximum Y;
`mirror X` / `mirror Y` of the printer profile flip it further (`mirror Y` cancels the row flip). The
built-in Mono 4K mirrors X, like PrusaSlicer's Anycubic profiles. Sliced layers have row 0 at minimum Y.
