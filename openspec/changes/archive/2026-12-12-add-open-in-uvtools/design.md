# Design

## Context

- Export: `SliceController::exportFile(QUrl)` writes in a worker through the format registry and emits
  `exportFinished(ok, path)`; the save dialog lives in `SlicePanel.qml`; checks may ask for confirmation first.
- Settings: `SettingsStore` (typed, validated QSettings) exposed by `Preferences`; the Preferences window has sections
  Navigation, SpaceMouse, Mouse, Models, Units.
- UVtools on Linux: AUR installs `/usr/bin/uvtools`; releases are AppImages (`UVtools_linux-x64_<v>.AppImage`); Windows
  MSI installs `C:\Program Files\UVtools\UVtools.exe`. UVtools opens a file given as its first argument.

## Goals / Non-Goals

**Goals:** one click from a sliced plate to the file open in UVtools; no dialogs on the way when UVtools is found;
clear message when it is not.

**Non-Goals:** see proposal.

## Decisions

1. **Reuse the export job.** `exportFile` gets an internal variant `exportTo(path, purpose)`; Open in UVtools calls it
   with a cache path and, on success, starts UVtools. The result fingerprint already used for "outdated" plus the
   printer and resin ids identify "the same result"; the last successful export (path + fingerprint) is remembered,
   and an existing file with that fingerprint is reused.
2. **Cache folder** `QStandardPaths::CacheLocation/uvtools`; file name from the first model's name (sanitised) plus
   the extension; a name clash appends `-2`, `-3`. After each write, files beyond the newest 10 are removed (only
   files ResinForge wrote: same folder, known extensions).
3. **Locator** `ExternalTools::findUvtools(configuredPath)` returns the first existing executable: configured path,
   `QStandardPaths::findExecutable("uvtools"/"UVtools")`, AppImage globs (newest version by name), Windows install
   folders. Pure function over a list of candidate paths so tests can pass their own.
4. **Start** with `QProcess::startDetached(program, {file})`; failure (not executable, missing) → message in the Slice
   panel "Could not start UVtools: …".
5. **Preferences "External tools"**: path field + Browse… + "Found: <path>" / "Not found" + Test (starts UVtools without
   a file). Stored as `tools/uvtoolsPath` (empty = automatic). Applied immediately like the other sections.

## Risks / Trade-offs

- AppImages need FUSE (or extraction); a failed start is reported as is.
- Cache files can be large (hundreds of MB for big printers) → keep only 10.
