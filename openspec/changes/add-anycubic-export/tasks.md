## 1. Core

- [x] 1.1 `core/formats/binary.hpp`: little-endian writer/reader helpers; unit tests
- [x] 1.2 RLE4 (PW0) encode/decode with CRC, 16-level quantization, mirroring/orientation while encoding; unit tests (long runs, solid/AA pixels, mirror)
- [x] 1.3 Anycubic container writer (file mark, header, preview, layer definitions, extra/machine for 516) and reader; machine table (`pwma`); unit tests: round trip of a sliced model, header values, version 515 vs 516
- [x] 1.4 Built-in Mono 4K → `pwma`, `knownOutputFormats` = {pwma}; spec/tests updated
- [x] 1.5 Benchmark: export 1000 Mono 4K layers; `docs/perf/export.md`; `docs/formats/anycubic.md`

## 2. App

- [ ] 2.1 Preview image from the sliced layers (224 × 168, RGB565)
- [ ] 2.2 `SliceController::exportFile`: worker, progress, cancel, `.part` + rename, result message; unsupported-format refusal
- [ ] 2.3 Slice panel: *Export…* button with save dialog (`<model>.pwma`), progress, messages

## 3. Verification

- [ ] 3.1 GUI self-test `gui.slice` extended: export, read back, compare layer count and a layer
- [ ] 3.2 Docs: README, CLAUDE.md
- [ ] 3.3 Manual check: file opens in UVtools with matching values (user), ideally a test print
