# Proposal

## Why

The slicing path for the first print is done; the next steps (a real print, other people trying it) need builds that
install without compiling. There is no release pipeline, no install rules, no icon or desktop integration, and the
version is a bare `0.1.0` with no way to mark a pre-release. The first release will be an alpha.

## What Changes

- **Versioning:** the version comes from the git tag (`v0.1.0-alpha.1`): CMake's numeric version stays in
  `CMakeLists.txt`, a pre-release suffix is passed by the release build and shown by `--version`, the window title
  and the new About dialog. Untagged builds show `-dev`.
- **Install rules** (`cmake --install`): the binary, a `.desktop` file, the icon (SVG + PNG sizes), AppStream
  metainfo, MIME type for `.rfproj`, license and third-party notices.
- **App identity:** the application icon (from `assets/icons`), a symbolic icon for the system theme, Windows executable icon and
  version resource.
- **Help → About ResinForge:** version, Qt version, license (AGPL-3.0-or-later), link to the source, third-party
  notices (Qt LGPL-3.0, miniz MIT, libspnav BSD).
- **Linux packages:**
  - **AppImage** (x86_64) — the universal package: current Qt bundled (6.12; it sends the window icon on Wayland) (incl. Wayland and XCB platform plugins and
    QML imports), libspnav bundled (the SpaceMouse needs spacenavd on the host as today), built on Ubuntu 22.04 for an
    older glibc baseline.
  - **Arch PKGBUILD** in `packaging/arch/` (for the AUR later), built against the system Qt; CI builds it in the Arch
    container to keep it working.
- **Windows (x64):** an **Inno Setup installer** (per-user install without admin rights by default, Start menu
  entry, `.rfproj` association, uninstaller) and a **portable ZIP** from the same windeployqt folder (settings still
  go to the registry/AppData as today; a portable mode is not part of this change).
- **Release workflow** (`.github/workflows/release.yml`): on a `v*` tag, and on demand as a dry run. Builds,
  runs the unit tests, smoke-starts each package (`--version`, and the AppImage with `--grab` under Xvfb), collects
  the packages and `SHA256SUMS`, and creates a **draft** GitHub pre-release for tags with `-alpha`/`-beta`/`-rc`.
  Publishing the draft stays a manual step.

## Capabilities

### New Capabilities
- `release-packaging`: versioning, install layout, Linux and Windows packages, the release workflow, About.

### Modified Capabilities
_None._

## Impact

- `CMakeLists.txt` (install rules, version suffix), `src/app` (About dialog, Windows resource, icon resource),
  `packaging/` (desktop file, metainfo, MIME, icons, Inno Setup script, PKGBUILD, notices), `.github/workflows/`.
- No runtime behavior changes apart from About and the version string.
- Windows binaries are unsigned: SmartScreen warns on first start (signing later, e.g. SignPath for open-source once
  the repo is public).
