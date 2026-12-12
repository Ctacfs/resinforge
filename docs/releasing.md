# Releasing

Releases are built by `.github/workflows/release.yml`: an AppImage (Ubuntu 22.04, current Qt bundled), the Arch
package (built and checked, not attached), a Windows installer (Inno Setup) and a portable ZIP, plus `SHA256SUMS`.

## Version

- `project(VERSION X.Y.Z)` in `CMakeLists.txt` is the numeric version.
- `RESINTINKER_VERSION_SUFFIX` (CMake cache) is appended for display: `-dev` by default, the tag's suffix in release
  builds (`-alpha.1`, `-beta.2`, `-rc.1`), empty for a final release.
- The tag is `vX.Y.Z[-suffix]`; the workflow fails when `X.Y.Z` differs from the CMake version.

## Steps

1. On `main`, make sure CI is green and both test suites pass locally.
2. Bump `project(VERSION …)` if needed, add a `<release>` entry to
   `packaging/linux/io.github.deepfoundry.ResinTinker.metainfo.xml` and update `_tag` in `packaging/arch/PKGBUILD`;
   merge that.
3. Tag and push: `git tag -a v0.1.0-alpha.1 -m "ResinTinker 0.1.0-alpha.1" && git push origin v0.1.0-alpha.1`.
4. The workflow builds and smoke-tests the packages and creates a **draft** release (a pre-release when the tag has
   a suffix). Check the files, edit the notes and publish the draft by hand.
5. For the AUR: put the release tarball's SHA-256 into `sha256sums` of the PKGBUILD (`updpkgsums`), generate
   `.SRCINFO` (`makepkg --printsrcinfo > .SRCINFO`) and push to the AUR repository.

## Dry run

Run the workflow by hand (Actions → Release → Run workflow) on a branch, or open a pull request that changes
`packaging/`, `cmake/Install.cmake` or the workflow: the packages are kept as workflow artifacts and no release is
created.

## Notes

- The Windows files are not signed yet (SmartScreen warns once).
- Icons: the sources are in `assets/icons` (the plain one without a background is the application icon, `-mono` the
  symbolic one, `-tile` with a background is spare); `packaging/icons/render.sh` copies them and renders the PNGs and
  the `.ico`.
- The installer's `AppId` in `packaging/windows/resintinker.iss` must never change (upgrades and uninstalling).
