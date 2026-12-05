# Proposal

## Why

ResinForge targets Linux, Windows and macOS, but so far it has only been built on one Arch Linux machine. Cross-platform breakage (MSVC warnings, missing headers, Qt version differences) is cheapest to catch while the codebase is small. The project also promises measurable quality (tests, sanitizers, a working GPU viewport); CI makes that checkable on every pull request instead of relying on the developer's machine.

## What Changes

- Add a GitHub Actions workflow that builds and tests ResinForge on:
  - **Linux / Arch** (latest Qt from the distribution, same as the main dev machine): Debug + ASan/UBSan build, unit tests, and headless GUI smoke tests.
  - **Linux / Ubuntu** with Qt 6.8 LTS: release build + unit tests — guards the minimum supported Qt version.
  - **Windows / MSVC** with Qt 6.8 LTS: release build + unit tests.
  - **macOS / Apple Clang** with Qt 6.8 LTS: release build + unit tests.
- Treat compiler warnings as errors in CI.
- Add opt-in GUI smoke tests to CTest (`RESINFORGE_GUI_TESTS=ON`) that run the app with `--grab` and `--self-test-zoom` on a generated mesh; make `--self-test-zoom` exit non-zero when the pick over the model misses.
- Keep CI usage within the free minutes of a private repository (see design: Windows on pull requests, macOS on demand until the repository becomes public).
- Pin third-party actions to commit SHAs and let Dependabot keep them up to date.
- Fix whatever the new platforms reveal (compiler errors/warnings), without changing behavior.

## Non-goals

- Packaging and releases (AppImage, Flatpak, installers, signed builds).
- GUI smoke tests on Windows/macOS (headless GPU on hosted runners is unreliable; revisit later).
- Formatting / static-analysis gates (clang-format, clang-tidy) — a later change once the code style settles.
- Configuring branch protection on GitHub — the user decides and enables it in repository settings.
- Performance regression gating in CI (hosted runners are too noisy; benchmarks stay manual on the reference machine).

## Capabilities

### New Capabilities
- none — CI is project tooling; no user-visible behavior changes (`skip_specs: true`).

### Modified Capabilities
- none

## Impact

- New: `.github/workflows/ci.yml`, `.github/dependabot.yml`, GUI smoke tests under `tests/app/`.
- Changed: `src/app/main.cpp` (self-test exit code), CMake option `RESINFORGE_GUI_TESTS`, possibly small portability fixes across `src/`.
- CI dependencies: GitHub-hosted runners, `jurplel/install-qt-action` (aqtinstall) for Qt on Ubuntu/Windows/macOS, Arch Linux container image.
- Networking: none in the application. CI downloads toolchains and GoogleTest at build time.
