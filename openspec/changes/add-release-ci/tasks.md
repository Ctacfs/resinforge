## 1. Version and identity

- [x] 1.1 `RESINFORGE_VERSION_SUFFIX` (default `-dev`), shown by `--version`, the log, the window title and About
- [x] 1.2 Application icon (SVG, PNG 16–512, `.ico`), Windows resource (icon, VERSIONINFO)
- [x] 1.3 Help → About ResinForge (version, Qt, license, source link, third-party notices)

## 2. Install layout

- [x] 2.1 `install()` rules: binary, desktop entry, icons, metainfo, MIME type, LICENSE, THIRD-PARTY-NOTICES
- [x] 2.2 Check: `desktop-file-validate` and `appstreamcli validate` in CI

## 3. Packages

- [x] 3.1 AppImage script (linuxdeploy + Qt plugin, pinned and checksummed; Wayland + XCB; libspnav)
- [x] 3.2 Arch PKGBUILD in `packaging/arch/`
- [x] 3.3 Inno Setup script (per user by default, Start menu, `.rfproj`, upgrade, uninstall) and portable ZIP

## 4. Workflow

- [x] 4.1 `release.yml`: tag/version check, Linux AppImage job (build, unit tests, smoke `--grab`), Arch PKGBUILD
      job, Windows job (build, unit tests, windeployqt, ZIP, installer, silent install/uninstall smoke), checksums,
      draft pre-release for tags, artifacts for manual runs
- [ ] 4.2 Dry run on the branch (workflow_dispatch) and check the artifacts

## 5. Docs

- [x] 5.1 README (downloads, AppImage note, Windows SmartScreen note), `docs/releasing.md` (how to tag a release),
      CLAUDE.md
- [ ] 5.2 Manual check by the user: AppImage on the dev machine (Wayland, SpaceMouse), Windows installer/portable
