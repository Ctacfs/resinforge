# Design

## Context

The minimum Qt is raised from 6.8 to 6.10 (decision 8); packages bundle current Qt (6.12). The app uses Qt private GUI API (`GuiPrivate`), so a
binary is tied to the exact Qt it was built with: distro packages must be rebuilt on Qt updates (fine for Arch/AUR),
and self-contained packages must bundle Qt. Linux users run Wayland or X11; the SpaceMouse goes through libspnav and
the spacenavd daemon. The repository is public.

## Goals / Non-Goals

**Goals:** packages that install and start on common Linux distributions and on Windows 10/11 without a build;
reproducible from a tag; nothing published without the user.

**Non-Goals:** macOS; Flatpak/Flathub (needs a public repo and a Flathub review — later, the AppImage covers the
alpha); `.deb`/`.rpm` (distro Qt is older than the minimum on Debian and Ubuntu 24.04 LTS, so they would have to bundle Qt
anyway — the AppImage does that); code signing; auto-update; a portable mode that keeps settings next to the exe.

## Decisions

1. **Version:** `project(VERSION 0.1.0)` stays the numeric source of truth; `RESINFORGE_VERSION_SUFFIX` (cache
   string, default `-dev`) is appended for display. The release workflow checks that the tag `vX.Y.Z[-suffix]`
   matches the CMake version and passes the suffix (`-alpha.1`, or empty for a final release). Windows VERSIONINFO
   gets the numeric part.
2. **AppImage via linuxdeploy + linuxdeploy-plugin-qt** (pinned by checksum): it follows QML imports (`QML_SOURCES_PATHS`)
   and bundles platform plugins. `EXTRA_PLATFORM_PLUGINS=libqwayland-egl.so;libqwayland-generic.so` plus the Wayland
   shell integration plugins, so it runs natively on Wayland and falls back to XCB. The AppImage bundles current Qt
   (6.12.1): its Wayland client sends the window icon through xdg-toplevel-icon, so an AppImage (no installed
   desktop file) shows its icon in KWin and other compositors that support it. Built on
   `ubuntu-22.04` with Qt from install-qt-action (its Linux binaries need glibc 2.28+, so the 22.04 runner sets the baseline at 2.35 —
   Ubuntu 22.04, Debian 12, Fedora 36+, current Arch). Smoke test: `--appimage-extract-and-run --grab` under Xvfb
   with software GL, the same path as the GUI tests.
3. **Arch PKGBUILD** builds from the tag's source tarball with system Qt and libspnav; the CI job runs `makepkg` in
   the existing Arch container (no publishing to the AUR in this change).
4. **Windows: Inno Setup** (free, scriptable, available on the runner via Chocolatey) over WiX/MSI: per-user install
   (`PrivilegesRequired=lowest`, with the option to install for all users), Start menu shortcut, `.rfproj`
   association, uninstaller, upgrade in place by AppId. The portable ZIP is the same windeployqt folder zipped
   (`windeployqt --qmldir src/app/qml --no-translations`, plus the MSVC runtime DLLs so no VC++ redistributable is
   needed).
5. **Release job** creates a draft release with `gh release create --draft --prerelease` (pre-release when the tag has
   a suffix) and uploads `ResinForge-<ver>-x86_64.AppImage`, `ResinForge-<ver>-windows-x64-setup.exe`,
   `ResinForge-<ver>-windows-x64-portable.zip`, `SHA256SUMS`. A manual dry run (`workflow_dispatch`) uploads the same
   files as workflow artifacts only. GitHub adds the source archives (AGPL source offer).
6. **Icon:** the user's icons in `assets/icons`: the plain variant without a background is the application icon
   (matches the user's desktop), the monochrome one is installed as the symbolic icon (tinted by the desktop), the
   tile variant stays spare. The PNGs (16–512) and the
   `.ico` are rendered with `packaging/icons/render.sh` (rsvg-convert + ImageMagick) and committed, so builds need no
   extra tools; re-run the script when the icons change.
7. **About** is a small QML dialog (Help menu); notices are installed as `THIRD-PARTY-NOTICES.txt` and shown from it.

8. **Minimum Qt 6.10** (was 6.8). Qt 6.8's OpenGL backend drew the plate grid with a stale matrix (the grid stayed
   fixed on the screen while the camera moved; seen in the first AppImage) and does not send the window icon on
   Wayland; both are fine on 6.10.2 (checked with a local build) and 6.12. 6.10 is the oldest Qt of a supported Ubuntu
   release that is newer than the old minimum (26.04 LTS: 6.10.2, 26.10: 6.11.2; 24.04 LTS ships 6.4, below any
   minimum we had); the Qt installer offers it on Windows. CI's minimum job becomes `linux-qt-min` (Qt 6.10.2).

## Risks / Trade-offs

- Unsigned Windows binaries trigger SmartScreen → documented in the release notes.
- AppImage on very old distributions (glibc < 2.35) will not start → stated in the notes; Flatpak later.
- linuxdeploy downloads at CI time → pinned versions and SHA-256 checks.
