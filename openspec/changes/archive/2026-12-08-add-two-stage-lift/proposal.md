# Proposal

## Why

Peeling a layer off the FEP is the riskiest moment of a print: lifting slowly while the layer separates and fast
afterwards saves time without tearing details off; coming back fast and slowing down near the vat lets the resin
flow out from under the platform without pressing on the fresh layer. ChituBox calls this two-stage motion (TSMC).
The `.pwma` 516 file the Mono 4K uses has a table for it (EXTRA + the "advanced mode" flag), which ResinForge
currently writes with the second stage off.

What a printer does with these settings belongs to the printer profile: the Mono 4K's format stores no retract
distances (the platform comes back the way it went up), so that has to be described there, not in the resin. The
unsupported-options list gets the same treatment: what the printer uses instead of an unsupported option moves
from a table in the code into the printer profile.

## What Changes

- **Resin profile**, for the bottom and the normal layers each:
  - lift: the existing height and speed are the first, slow stage; new "Lift height 2" / "Lift speed 2" are the
    second, fast stage (height 0 = one stage, the default);
  - retract: "Retract speed" (fast) — a bottom one is added, the normal one is the existing retract speed — and new
    "Retract height 2" / "Retract speed 2" (the slow distance near the vat and its speed). The fast distance is the
    rest of the total lift, so the platform always returns to the next layer;
  - older profiles load as one stage: second lift heights 0, the new retract speeds equal to the retract speed, the
    slow retract distances equal to the first lift heights (the same movement and time as today).
- **Printer profile**: each unsupported resin option names what the printer uses instead (another resin field or
  nothing). The built-in Photon Mono 4K: bottom light-off delay → normal light-off delay; bottom and normal
  "Retract height 2" → the first lift height of that group (its format mirrors the lift). The printer manager's
  checklist gets a "uses instead" choice per ticked option, pre-filled with the usual counterpart.
- **Slice panel**: the new rows in Bottom layers and Normal layers; the Motion section goes away (its retract speed
  moves into Normal layers); the second-stage speeds are dimmed while the second lift height is 0; tooltips of
  unsupported options name the replacement from the printer profile.
- **Print time** counts both stages up and down, with the printer's replacements applied.
- **Export**: version 516 writes the EXTRA table with both stages and sets advanced mode when a second stage is
  used; the header and layer definitions carry the total lift height, as UVtools does. Version 515 (no EXTRA table)
  writes the total height at the first-stage speed.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `resin-profiles`: Resin profile contents (two-stage lift and retract fields); Slice panel and resin selection
  (sections, tooltip from the printer profile).
- `printer-profiles`: Printer profile contents (replacement per unsupported option; Mono 4K entries); Printer
  manager ("uses instead" choice).
- `slicing`: Print statistics (two-stage movement times).
- `file-export`: Anycubic PWMA file (two-stage EXTRA table, advanced mode).

## Impact

- `core::ResinProfile` and its field table (UI, JSON, validation), `core::PrinterProfile::unsupportedResinFields`
  becomes a map key → replacement (JSON object; the list form written by the previous change still loads),
  `printerAdjusted`, `printstats`, `formats/anycubic` writer and reader, PrusaSlicer INI extension lines,
  `PrinterController`, `SlicePanel.qml`, `PrinterManager.qml`, `docs/formats/anycubic.md`.
- Tests: core (times per stage, one stage = today's numbers, Mono 4K mirroring, `.pwma` round trip of the stages and
  the flag, old resin and printer files), GUI (new fields, replacement in the manager and the tooltip, export read
  back).
- To verify on the printer: the Mono 4K firmware follows the EXTRA table and mirrors the lift when coming back.
