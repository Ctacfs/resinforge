# Proposal

## Why

Printer formats differ in which resin settings they can carry: the Photon Mono 4K's `.pwma` has one light-off delay
("wait time before cure") for all layers, so the resin's bottom light-off delay never reaches the printer, yet the
panel lets the user edit it and the time estimate uses it. Other printers will lack other options. The printer profile
should say which resin options its machine does not support, so the panel shows them as unavailable and the estimate
follows what the printer will actually do.

## What Changes

- **Printer profile**: a list of unsupported resin options (resin field keys); shown and edited in the printer
  manager as a checklist, stored in JSON (missing = none), the built-in Photon Mono 4K lists the bottom light-off delay.
- **Slice panel**: an unsupported option stays visible with its value but is disabled, with a tooltip "<printer> does
  not support this option" (plus what the printer uses instead when there is one, e.g. "uses the normal light-off
  delay for all layers").
- **Print time**: an unsupported bottom option counts as its normal counterpart (bottom light-off → normal light-off,
  bottom lift height/speed → normal), so the estimate and the time to a layer match the printer; other unsupported
  options keep their value in the estimate.
- Panel grouping in the spec catches up with the Size compensation and Best for sections.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `printer-profiles`: Printer profile contents (unsupported options), Printer manager (checklist).
- `resin-profiles`: Slice panel and resin selection (disabled unsupported options, section list).
- `slicing`: Print statistics (unsupported bottom options count as normal).

## Impact

- `core::PrinterProfile::unsupportedResinFields`, built-in Mono 4K, JSON in `PrinterProfileStore`, `PrinterController`
  (QML list), `PrinterManager.qml`, `SlicePanel.qml` (`ParamRow` disabled + tooltip), `core::printerAdjusted(resin,
  printer)` used by the statistics.
- PrusaSlicer printer import/export: not mapped (no such setting there); ResinForge's INI export keeps it as a
  `; resinforge.*` extension line.
- Tests: core (JSON round trip, estimate with the fallback), GUI (disabled field with tooltip, manager checklist).
