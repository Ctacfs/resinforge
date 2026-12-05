# Proposal

## Why

The printer is hard-coded (`kPhotonMono4K`): plate size, build height and resolution are compile-time
constants. Slicing and export need the printer's exact screen geometry and output format, and users with
other printers (or a modified Mono 4K) need to describe their machine. The printer must be switchable on
the fly, independently of the application preferences, and profiles should be shareable — ideally with
PrusaSlicer, whose SLA profile format is open (INI).

## What Changes

- **Printer profiles**: name, vendor/model, notes, screen resolution (px), screen size (mm; pixel size is
  derived), build height, image mirroring (X/Y) and orientation, output file format.
- **Built-in profiles** (read-only, shipped with the app; first: Anycubic Photon Mono 4K) and **user
  profiles** stored as versioned JSON files in the user's data directory.
- **Printer selector**: the printer name in the top bar becomes a drop-down list (built-in and user
  profiles, then "Manage printers…"). Switching applies immediately in every mode: plate drawing, build
  volume check, free-spot placement and Arrange use the new dimensions. The choice is remembered.
- **Printer manager window**: list of profiles with New, Duplicate, Delete, and the profile's
  fields (renaming by editing the name). Built-in profiles are shown read-only (Duplicate to customize). Edits to a user profile are saved
  explicitly (Save / Revert); invalid values are rejected with a message.
- **PrusaSlicer compatibility**: import printer profiles from PrusaSlicer INI files (single exported
  config or a config bundle with SLA printer sections) and export a profile as a PrusaSlicer INI.
  ResinForge-only fields survive a round trip.
- The printer is **not** part of the Slice panel: per the decision, the printer is only chosen from the
  list; resin/print parameters (layer height, exposure, anti-aliasing …) come with resin profiles.

## Non-goals

- Resin profiles and the Slice panel (next change: `add-resin-profiles`).
- Slicing and file export (later changes); the output format field is stored but not used yet.
- Importing ChituBox, Lychee or Photon Workshop profiles (closed formats).
- An online profile repository; profile sharing is by files.
- Non-rectangular plates or plates offset from the screen; the printable area is the screen.
- Undo for printer switching or profile edits (they are application data, not scene edits).

## Capabilities

### New Capabilities
- `printer-profiles`: built-in and user printer profiles, selection, manager, persistence, PrusaSlicer
  import/export, and the effect of the current printer on the plate and build volume.

### Modified Capabilities
- None: the viewport, build volume check and layout already refer to "the selected printer"; they now read
  its dimensions from the current profile instead of a constant.

## Impact

- `src/core`: `printer.hpp` (profile struct, validation, derived values) and `prusa_ini.hpp` (Qt-free INI
  parse/serialize and the field mapping), with unit tests.
- `src/settings`: `ProfileStore` (JSON files, built-ins from resources, listing, save/rename/delete) and
  the current printer id in the settings file.
- `src/app`: `PrinterController` (QML singleton `Printers`), top-bar selector, `PrinterManager.qml`;
  the scene build volume, renderer plate geometry and viewport plate bounds become dynamic.
- New GUI self-test for switching printers and the manager.
