# Chitu CTB (`.ctb`)

Written by ChiTuBox for printers with a ChiTu board (Elegoo Mars, Phrozen, …). ResinTinker writes versions 2–4 and reads
them back; the code is a port of UVtools' `ChituboxFile.cs` and `CtbRleCodec.cs` (AGPL-3.0-or-later, © Tiago Conceição).
Little-endian, floats are IEEE-754 single precision, speeds in mm/min.

| Version | Magic | Written by | Adds |
|---|---|---|---|
| 2 | `0x12FD0086` | ChiTuBox ≤ 1.6 | — (print parameters `Padding4 = 0x1234`) |
| 3 | `0x12FD0086` | ChiTuBox 1.6.3–1.8.x (software version `0x01080100` for 1.8.1) | extended layer definitions |
| 4 | `0x12FD0106` | ChiTuBox 1.9.0 (`0x01090000`) | print parameters v4, disclaimer (320 bytes), two-stage lift, transition layers |

Encrypted CTB (AES; ChiTuBox 1.9+ "v4 encrypted", v5) and `.cbddlp`/`.photon` are not supported.

## Layout (order as ChiTuBox writes it)

1. **Header**, 112 bytes: magic, version, bed X/Y/Z (mm), 2 × unknown, total height, layer height, exposure, bottom
   exposure, light-off delay, bottom layer count, resolution X/Y, large preview address, layer table address, layer
   count, small preview address, print time (s), projector type (1 = LCD, mirrored), print parameters address and size
   (60), anti-alias level (always 1 in CTB: grey levels are in the RLE), light PWM and bottom light PWM (u16, 255),
   encryption key, slicer info address and size (76).
2. **Previews**, large 400 × 300 then small 200 × 125: a 32-byte record (width, height, image address, image length,
   4 × unknown) followed by RGB15 RLE: 16-bit words in RGB565 layout where bit `0x20` (lowest green bit) flags a
   repeat; a flagged word is followed by a 16-bit count `(n - 1) | 0x3000` (12 bits).
3. **Print parameters**, 60 bytes: bottom lift height and speed, lift height and speed, retract speed, volume (ml),
   weight (g), cost, bottom light-off delay, light-off delay, bottom layer count, 4 × padding. Lift heights are the
   total of both stages.
4. **Slicer info**, 76 bytes + machine name (no terminator): bottom lift 2 height/speed, lift 2 height/speed,
   retract 2 height/speed, rest after lift, machine name address and size, anti-alias flag (u8; ChiTuBox 1.8.1 writes
   7, UVtools 15), padding (u16), per-layer settings (u8; 0 = the printer uses the bottom/normal values), modified time
   (minutes since 1970), anti-alias level, software version, rest after retract, rest after lift 2, transition layer
   count, print parameters v4 address, 2 × padding.
5. **Version 4**: the disclaimer text, then print parameters v4 (bottom retract speed and speed 2, padding, 4.0,
   padding, 4.0, rest after retract / after lift / before lift, bottom retract 2 height, 2 × unknown, 5, last layer
   index, 4 × padding, disclaimer address and length, resin parameters address (v5), 380 reserved bytes).
6. **Layer definitions**, 36 bytes each: Z position, exposure, light-off delay, data address, data size, page number
   (address / 4 GB), table size (36, or 84 from version 3), 2 × unknown.
7. **Layer data**; from version 3 each layer's data is preceded by an **extended definition** (84 bytes: a copy of the
   layer definition, total size = 84 + data size, lift height/speed, lift 2 height/speed, retract speed, retract 2
   height/speed, rest before lift / after lift / after retract, light PWM).

## Layer RLE

Each entry is one byte with the 7-bit grey (pixel value `>> 1`); when the high bit is set a run length follows in 1–4
bytes: `0xxxxxxx` (≤ 127), `10xxxxxx` + 1 byte (≤ 0x3fff), `110xxxxx` + 2 bytes (≤ 0x1fffff), `1110xxxx` + 3 bytes.
Decoding gives `grey << 1 | 1` (0 stays 0). Rows follow the PrusaSlicer convention (row 0 at the maximum Y), the printer
profile's mirroring is applied, as for the Anycubic files.

## Encryption key

ChiTuBox stores a non-zero key and XORs every layer's data with a keystream: `init = key * 0x2d83cdac + 0xd8a83423`,
`k = (layer * 0x1e1530cd + 0xec3d47cd) * init`, each 32-bit little-endian word XOR `k`, then `k += init`; the trailing
bytes take the low bytes of `k`. Key 0 means "not encrypted": ResinTinker writes 0 and its reader undoes the keystream
when reading ChiTuBox files. Whether every firmware accepts key 0 is checked by printing (open question for the Mars 2
Pro).

## Options per version

CTB 2/3 cannot store a second lift or retract stage, a separate bottom retract speed or transition layers; the
registry marks them unsupported for these versions (`ctb::unsupportedFor`), so they are greyed out and replaced in the
estimate and the file. Version 4 stores them all.
