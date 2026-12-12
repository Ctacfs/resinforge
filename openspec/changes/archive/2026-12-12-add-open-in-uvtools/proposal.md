# Proposal

## Why

The user checks every sliced file in UVtools (layer inspection, issues, repairs) and finds switching programs tedious.
The release roadmap puts UVtools integration right after support for other printers, and the README already promises
"one click to open the sliced file there". Today the user has to export, find the file and open it in UVtools by
hand.

## What Changes

- **"Open in UVtools"** button in the Slice panel next to *Export…*: writes the current slice in the printer's format
  and starts UVtools with that file, without the save dialog.
  - If the current result was already exported to a file and nothing changed since (same slice, same printer and
    resin), that file is opened as is.
  - Otherwise the file is written to ResinForge's cache folder (`<cache>/uvtools/<model name>.<ext>`); the folder keeps
    the files of the last 10 openings and older ones are deleted.
  - No pre-export confirmation for warnings: the point is to look at the result in UVtools.
  - Progress and cancellation as for export; a readable message when UVtools cannot be started.
- **Finding UVtools**: a path in Preferences (new section "External tools"), empty = automatic: `uvtools` / `UVtools`
  on the `PATH` (Arch's AUR package, Flatpak export), `UVtools*.AppImage` in `~/Applications`, `~/.local/bin`, `/opt`
  and `/opt/uvtools`, and on Windows `%ProgramFiles%\UVtools\UVtools.exe` and the per-user install folder. The section
  shows what was found and offers "Browse…" and "Test".
  - When nothing is found, the button stays enabled and says so on click, with a link to UVtools' releases page
    (opened in the browser only when the user clicks it).
- UVtools is started detached (ResinForge does not wait for it, closing ResinForge does not close it).

## Non-goals

- Re-importing files changed in UVtools, two-way sync, UVtools' command-line operations (repairs, conversions).
- Bundling or installing UVtools.
- macOS (not targeted yet; the code path is there but untested).
- Network: none; the releases link is only opened in the browser on the user's click.

## Capabilities

### New Capabilities
- `uvtools-integration`: the Open in UVtools action, locating UVtools, the cache of opened files.

### Modified Capabilities
- `preferences`: a new "External tools" section with the UVtools path.

## Impact

- App: `SliceController` (export to a given path without the dialog, "last exported file" tracking), new
  `ExternalTools` helper (locate, start detached via `QProcess::startDetached`), `SlicePanel.qml` button,
  `PreferencesWindow` section; settings key `tools/uvtoolsPath`.
- Tests: core-free; GUI self-test with a fake "UVtools" script that records its arguments (path set in an isolated
  config), cache pruning, "not found" message.
