# Proposal: rename ResinForge to ResinTinker

## Why

"ResinForge" is already the name of an earlier resin slicer project. Keeping it would confuse users and invites a
naming dispute. The project is still young (alpha releases, few users), so renaming now is cheap; later it gets
harder with every release, package and link. "ResinTinker" keeps the craftsman/fantasy theme (tinker gnomes) and was
free everywhere we checked: GitHub organization, `.com/.org/.io/.app` domains, software products and trademarks.

## What Changes

- **Visible name**: window title, About, menus, dialogs, file filters, messages, README and docs say ResinTinker.
- **Identity**: application and organization name `ResinTinker` (settings and data folders), desktop/AppStream id
  `io.github.deepfoundry.ResinTinker` (metainfo declares the old id as replaced), executable `resintinker`, icon file
  names (artwork unchanged), MIME type `application/x-resintinker-project`.
- **Project files**: new projects are `.rtproj` with format `resintinker-project`. `.rfproj` files and the
  `resinforge-project` format keep opening; saving such a project keeps its path.
- **Settings and profiles**: on the first start, ResinForge's settings, user profiles and recovery copy are copied
  (not moved); ResinForge's files stay untouched.
- **Files we write**: PrusaSlicer INI extension lines `; resintinker.<key>` (old `resinforge.` lines still read),
  the software name in Anycubic/CTB headers and the binary STL header.
- **Packaging**: AppImage/ZIP/installer named ResinTinker; the Windows installer keeps its AppId, so it upgrades a
  ResinForge installation in place and associates `.rtproj` and `.rfproj`; the Arch package `resintinker` replaces
  `resinforge`.
- **Code**: C++ namespace and include directory `resintinker`, CMake project, targets and options `RESINTINKER_*`,
  QML module `ResinTinker`, test and tool names, CI and release workflows.
- **Repository**: the user creates the `deepfoundry` GitHub organization (home for this and coming DIY projects in
  the same dwarven theme) and transfers the repository there under the name `ResinTinker`; the `ResinForge`
  organization is kept empty so that nobody can take the name and GitHub's redirects of old links keep working.
- Next release after the merge: `0.1.0-alpha.6`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `preferences`: new requirement to copy settings and profiles from ResinForge; scenarios name ResinTinker.
- `project-files`: `.rtproj` and `resintinker-project`, ResinForge projects still open.
- `printer-profiles`, `resin-profiles`: INI extension prefix `resintinker.`, `resinforge.` still read.
- `release-packaging`: names, ids, replaced AppStream id, package replacing `resinforge`, Windows upgrade.
- `model-import`, `file-export`, `home-screen`, `spacemouse-input`, `uvtools-integration`: the product name and
  extension in requirement text and scenarios.

## Non-goals

- New artwork for the icon (the current icons have no lettering; only file names change).
- Changing the behaviour of any feature.
- Rewriting history: archived OpenSpec changes, old release notes and git history keep the old name.
- Removing the compatibility code for ResinForge files (kept at least until 1.0).

## Network policy

No networking is added or changed.

## Impact

- Almost every file mentions the name (≈170 files); the change is mechanical apart from the compatibility parts.
- Users of 0.1.0-alpha.5 and earlier: settings and profiles are carried over; old project files open; the Arch
  package and the Windows installer upgrade cleanly; the AppImage is a new file name.
- The user's own steps: create the `deepfoundry` organization and transfer and rename the repository (after the PR
  is merged, before tagging the next release).
