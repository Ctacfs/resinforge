# Anycubic Photon Workshop files (binary family)

Reference: UVtools `UVtools.Core/FileFormats/AnycubicFile.cs` (AGPL-3.0-or-later). ResinTinker's
`src/core/formats/anycubic.cpp` is a field-by-field port of the parts needed to write the binary family: 18
extensions (`machines()`: extension, machine name, versions, default version) and file versions 515–518.
Little-endian; strings are zero-padded fixed-length fields. Not covered: the ZIP family (`.pm7`, `.pwsz`, `.pp1`, …)
and the version-1 files (`.photon`, `.pws`, `.pw0`, `.pwx`).

| Version | Tables | Header length | Machine table | Property fields | Adds |
|---|---|---|---|---|---|
| 515 | 5 | 80 | — | — | |
| 516 | 8 | 84 | 156 | 1 | extra (two-stage lifts), machine |
| 517 | 9 | 92 | 156 | 7 | header: grey 0, blur 0, resin type 0; software and model tables |
| 518 | 11 | 96 | 224 | 15 | header: intelligent mode 0; machine: pixel size µm, display count 1, resolution; sub-layers, second preview |

`max file version` in the machine table is the newest version of the extension, whatever version is written.
Checked against UVtools 7.0: every extension and version re-saved by `UVtoolsCmd convert` gives the same header,
layer definitions, layer data, extra, machine and sub-layer tables; the model bounds differ by the anti-aliased
edge (≤ 0.03 mm) since they are taken from lit pixels.

| Offset / table | Content (what ResinTinker writes) |
|---|---|
| File mark | `"ANYCUBIC"` (12), version, table count (table above), addresses: header, software (0 before 517), preview, colour table, layer definitions, extra (515: = layer data), machine (≥ 516), layer data, model (≥ 517), sub-layers and second preview (518). |
| `HEADER` | length per version (table above); pixel size µm (max of X/Y), layer height, normal exposure, light-off delay (normal; the format's only wait, "wait time before cure", used for every layer — no bottom light-off delay, no wait after lift or after cure), bottom exposure, bottom layers (float), normal lift height (total of both stages)/speed (stage 1), retract speed (fast), volume ml, anti-aliasing (1–16), resolution X/Y, weight 0, price 0, currency `"$"` (4), per-layer settings (transition layers > 0), print time s, transition layers, transition type 0, [516: advanced mode, 1 when a second lift stage is used; 517: grey, blur level, resin type; 518: intelligent mode]. |
| `PREVIEW` | length = 28 + data; width 224, `"x"` (4), height 168, RGB565 little-endian top-down preview. |
| Colour table | use-full-greyscale 0, count 16, 16 grey bytes `min((i+1)·255/AA, 255)`, unknown 0. |
| `LAYERDEF` | length 4 + 32·N; N; per layer: data address, data length, lift height, lift speed, exposure (bottom / transition / normal), layer height, non-zero pixels (lit in the 16-level file image, as UVtools counts them), padding. |
| `EXTRA` (≥ 516) | length field 24 (as UVtools); bottom: count 2, lift height 1, lift speed 1, retract speed 2 (slow, the stage-1 stretch near the vat, retracted last), lift height 2, lift speed 2, retract speed 1 (fast); normal: the same with the normal values. Two-stage lifts ("TSMC"); no retract distances: the platform comes back the way it went up (h2 fast, then h1 slowly) — the built-in Mono 4K profile maps "Retract height 2" to the first lift height. |
| `MACHINE` (≥ 516) | length 156 (518: 224); machine name (96, e.g. `"Photon Mono 4K"`, `"Photon Mono X 6K / M3 Plus"`), `"pw0Img"` (16), max AA 16, property fields, display width/height mm, machine Z, max file version, background 6506241; 518: pixel width/height µm (rounded to 0.001), padding, display count 1, padding, resolution X/Y (u16), padding. |
| `SOFTWARE` (≥ 517) | length 164; name `"ResinTinker"` (32), version (32), OS (64), `"3.3-CoreProfile"` (32). Written after the machine table. |
| `MODEL` (≥ 517) | length 48; min/max X, Y, Z of the lit area in mm, centered on the plate, rounded to 0.0001 (max Z = layers · layer height), supports 0, padding. |
| `SUBIMGS` (518) | count, 1, then per layer: data address, data length, non-zero pixels, 8 floats 0 — one sub-layer per layer. |
| `PREVIEW2` (518) | width 330, height 190, background 4293 / 0, RGB565 data. |
| Layer data | PW0 RLE per layer, no CRC: colour = 8-bit value >> 4; colours 0 and 15 as 2-byte runs (`colour << 12 | length`, length ≤ 4095), colours 1–14 as 1-byte runs (`colour << 4 | length`, length ≤ 15). Runs span rows. Decoded value = colour · 17. |

## Image orientation

As PrusaSlicer's SLA rasters: the file image is the plate seen from above with row 0 at the maximum Y;
`mirror X` / `mirror Y` of the printer profile flip it further (`mirror Y` cancels the row flip). The
built-in Anycubic profiles mirror X, like PrusaSlicer's Anycubic profiles. Sliced layers have row 0 at minimum Y.
