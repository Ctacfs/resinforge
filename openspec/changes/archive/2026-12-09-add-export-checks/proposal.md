# Proposal

## Why

Before the first real print, everything that can spoil it should be visible in one place in the Slice mode. Today the
signs are spread over the modes: a red model and a warning in Transform, islands only in Supports (and only while the
check there is on), red supports in Supports, closed cavities as a line in Slice. It is easy to export a file with a
model cut by the build volume or an unsupported island and only find out on the printer.

## What Changes

- A *Checks* section in the Slice panel, above *Export…*, filled from the current slice result and the scene:
  models outside the build volume, unsupported islands, closed cavities, invalid supports (not sliced), steep supports.
  Each check shows ✓ or ⚠ with a count; a click on a warning takes the user to the mode where it is fixed (Transform,
  Supports, Hollow) and frames the first problem.
- Island detection runs on every real slice (background, part of the slice job), with the minimum island size from
  the View block; the Supports mode's check and the Slice mode keep sharing results.
- *Export…* with warnings asks once for confirmation, listing them ("Export anyway" / "Cancel"). Export stays
  possible; nothing is blocked beyond today's rules.
- The closed cavities line moves into the Checks section.

## Capabilities

### New Capabilities
- `export-checks`: the Checks section, its checks and navigation.

### Modified Capabilities
- `file-export`: confirmation before exporting with warnings.

## Impact

- `SliceController` (checks list, islands in the slice job), `IslandController` (results shared both ways),
  `SlicePanel.qml`, `Main.qml` (mode switch and framing), self-test, docs.
- No file format or project changes.
