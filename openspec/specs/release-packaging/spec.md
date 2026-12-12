# release-packaging Specification

## Purpose
How ResinTinker is versioned, installed and packaged: the version string, the install layout, the Linux (AppImage,
Arch) and Windows (installer, portable ZIP) packages, the release workflow and the About dialog.

## Requirements

### Requirement: Version string
The application SHALL report its version as the CMake project version followed by a pre-release suffix: `-dev` for
local and CI builds, the tag's suffix (for example `-alpha.1`) for release builds, nothing for a final release. The
version SHALL be shown by `--version`, in the About dialog and in the log at start. A release build SHALL fail when
the tag does not match the CMake version.

#### Scenario: Alpha build
- **WHEN** the release workflow runs for the tag `v0.1.0-alpha.1`
- **THEN** `resintinker --version` prints `ResinTinker 0.1.0-alpha.1`

#### Scenario: Tag mismatch
- **WHEN** the tag is `v0.2.0` while CMake says 0.1.0
- **THEN** the release workflow fails before building

### Requirement: Install layout
`cmake --install` SHALL install the executable, a desktop entry, the application icon (SVG and PNG sizes), AppStream
metainfo (declaring the former id `io.github.ResinForge.ResinForge` as replaced), a MIME type for project files
(`.rtproj` and the former `.rfproj`), the license and the third-party notices, following the
platform's conventions (FHS paths on Linux).

#### Scenario: Linux install
- **WHEN** the project is installed to a prefix on Linux
- **THEN** `bin/resintinker`, `share/applications/*.desktop`, `share/icons/hicolor/*/apps/*`, `share/metainfo/*`,
  `share/mime/packages/*` and the license files are present and the desktop entry validates

### Requirement: Linux packages
Releases SHALL include an x86_64 AppImage that bundles Qt (with the Wayland and XCB platform plugins and all QML
imports the app uses) and libspnav, and starts on distributions with glibc 2.35 or newer without other installed
Qt. The repository SHALL contain an Arch Linux PKGBUILD that builds the release against the system Qt; CI SHALL
build it. The package SHALL be named `resintinker` and SHALL replace and conflict with the former `resinforge`
package.

#### Scenario: AppImage smoke test
- **WHEN** the release workflow builds the AppImage
- **THEN** it starts under Xvfb with a test model, writes a screenshot with `--grab` and exits 0

#### Scenario: PKGBUILD
- **WHEN** the Arch job runs `makepkg` on the PKGBUILD
- **THEN** a package is built and its `resintinker --version` succeeds

### Requirement: Windows packages
Releases SHALL include a Windows x64 installer and a portable ZIP built from the same deployed folder (Qt, QML
imports and the MSVC runtime included). The installer SHALL install per user without administrator rights by default
(with an option for all users), add a Start menu entry, associate `.rtproj` and `.rfproj` files, upgrade an existing installation
in place (including a ResinForge installation: the installer keeps its identity) and provide an uninstaller. The executable SHALL carry the application icon and version information.

#### Scenario: Portable start
- **WHEN** the portable ZIP is extracted on a Windows machine without Qt or the VC++ redistributable
- **THEN** `resintinker.exe --version` runs and prints the version

#### Scenario: Silent install
- **WHEN** the installer runs silently in CI
- **THEN** the application is installed under the user's programs folder and the installed `resintinker.exe --version`
  succeeds; the uninstaller removes it

### Requirement: Release workflow
A release workflow SHALL run on `v*` tags and on demand. It SHALL build the packages, run the unit tests, run the
smoke tests above, and produce `SHA256SUMS` for the packages. For a tag it SHALL create a draft GitHub release with the
packages attached, marked as a pre-release when the tag has a suffix; on demand it SHALL only keep the packages as
workflow artifacts. It SHALL never publish a release by itself.

#### Scenario: Alpha tag
- **WHEN** `v0.1.0-alpha.1` is pushed
- **THEN** a draft pre-release "ResinTinker 0.1.0-alpha.1" appears with the AppImage, the Windows installer, the
  portable ZIP and `SHA256SUMS`

#### Scenario: Dry run
- **WHEN** the workflow is started by hand on a branch
- **THEN** the packages are available as workflow artifacts and no release is created

### Requirement: About dialog
*Help → About ResinTinker* SHALL show the version, the Qt version, the license (AGPL-3.0-or-later) with a link to the
source repository, and the third-party notices (Qt under LGPL-3.0, miniz, libspnav where used).

#### Scenario: About
- **WHEN** the user opens Help → About ResinTinker
- **THEN** the dialog shows "ResinTinker 0.1.0-dev", the Qt version and the license
