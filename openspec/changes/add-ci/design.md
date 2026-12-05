# Design

## Context

See proposal.md for motivation. The build uses CMake presets (`dev` = Debug + ASan/UBSan, `release`), Qt ≥ 6.7 (`QQuickRhiItem`), optional libspnav, GoogleTest (system package or FetchContent). The repository is private on GitHub; GitHub's free plan gives a monthly minutes budget for private repositories, where Windows minutes count 2× and macOS 10×. Public repositories get hosted runners for free.

## Goals / Non-Goals

**Goals:**
- Every push to `main` and every pull request gets a Linux build with sanitizers, unit tests and a real (software-rendered) GPU smoke test.
- Windows and macOS builds catch portability problems before they pile up.
- A typical PR run finishes in under ~15 minutes wall clock.

**Non-Goals:**
- Reproducing GPU performance numbers in CI.

## Decisions

### Job matrix

| Job | Runner | Qt | Build | Tests | Trigger |
|---|---|---|---|---|---|
| `linux-arch` | `ubuntu-latest` + `archlinux:latest` container | distro (latest) | `dev` (Debug, ASan/UBSan), warnings as errors | unit + GUI smoke (Xvfb, Mesa llvmpipe) | push, PR, manual |
| `linux-qt-lts` | `ubuntu-24.04` | 6.8 LTS via aqtinstall | `release`, warnings as errors | unit | push, PR, manual |
| `windows` | `windows-latest`, MSVC | 6.8 LTS | `release`, warnings as errors | unit | PR, manual |
| `macos` | `macos-latest` (Apple Silicon) | current (6.12.x) | `release`, warnings as errors | unit | manual, or PR with label `ci:macos` |

*Why Arch for the main Linux job:* matches the primary dev machine and gets the newest Qt/GCC first. *Why Qt 6.8 LTS elsewhere:* it is the oldest LTS that satisfies our `QQuickRhiItem` requirement, so it guards the declared minimum; aqtinstall provides it identically on all three OSes. *Alternative:* distro Qt on Ubuntu — rejected, Ubuntu 24.04 ships Qt 6.4.

**macOS exception (found during implementation):** Qt 6.8.3, the last open-source 6.8.x, links the `AGL` framework that current Xcode no longer ships, so it cannot link on `macos-latest`. The macOS job therefore uses the current Qt (6.12.x, same as the primary dev machine); the 6.8 minimum stays guarded by `linux-qt-lts` and `windows`.

**Float parsing on Apple (found during implementation):** Apple's libc++ offers `std::from_chars` for floating point only on macOS 26+. CMake detects it (`RESINFORGE_HAVE_FLOAT_FROM_CHARS`); otherwise the ASCII STL parser falls back to a classic-locale stream, so Qt's process locale can never change the decimal separator. A unit test covers the locale independence. Choosing a macOS deployment target is left to the packaging change.

### Minutes budget (private repo)
Rough cost per full run: Linux jobs ~8 min each, Windows ~12 min ×2, macOS ~12 min ×10. Running macOS on every push could exhaust the free budget within a few busy days, so macOS runs only on manual dispatch or when a PR carries the `ci:macos` label, and Windows only on pull requests. When the repository becomes public, both switch to "every PR" (one-line trigger change, noted in the workflow).

### Concurrency
`concurrency: ci-${{ github.ref }}` with `cancel-in-progress: true`, so pushing again to a PR cancels the outdated run.

### Caching
- Qt via install-qt-action's built-in cache.
- Compiler cache (`ccache` on Linux/macOS, `sccache` or none on Windows initially) keyed by OS + compiler + `CMakeLists`/sources hash with a restore prefix — added only if build time exceeds the 15-minute goal.

### Headless GUI smoke tests
The Arch job runs the app under `xvfb-run` with `QT_QPA_PLATFORM=xcb` and Mesa's llvmpipe OpenGL, i.e. the real QRhi OpenGL path, rendered in software. New CTest tests (only when `RESINFORGE_GUI_TESTS=ON`, default OFF so local runs on a desktop do not pop up windows):
- `gui.grab` — generate a 50k-triangle sphere with `resinforge_genmesh`, run `resinforge --grab out.png sphere.stl`, expect exit code 0 and a non-empty PNG.
- `gui.zoom` — run `resinforge --self-test-zoom sphere.stl`; the self-test now exits with code 1 unless all three wheel events produced picks and the first one (screen center, over the fitted model) hit the model.
- `gui.bad-file` — run `--grab` on a garbage file; expect exit code 0 (app survives, error banner shown).

ASan in the GUI job runs with `detect_leaks=0` (driver/Qt leak noise), as documented in CLAUDE.md.

### Warnings as errors
CI configures with `-DRESINFORGE_WARNINGS_AS_ERRORS=ON`. Locally it stays OFF. Warnings from third-party headers (Qt, GoogleTest) are not our concern: Qt include dirs come in as system includes via imported targets; if MSVC still reports external warnings, use `/external:anglebrackets /external:W0`.

### Supply chain
- All third-party actions pinned to full commit SHAs (with the version as a comment); first-party `actions/*` pinned the same way for consistency.
- `.github/dependabot.yml` updates GitHub Actions weekly.
- Workflow `permissions: contents: read` (no write tokens).

### Portability fixes
Expected issues on MSVC/Apple Clang: `-Wconversion`-equivalent warnings at `/W4`, `std::from_chars` for `float` (see the Apple note above), `WIN32_EXECUTABLE`/`MACOSX_BUNDLE` paths for test invocation. Also found: up to Qt 6.8 `Qt6::GuiPrivate` comes from the `Gui` package, newer Qt ships a separate `GuiPrivate` package — the app's CMake handles both. Fixes must not change behavior; any fix that would is surfaced instead.

## Risks / Trade-offs

- [Arch rolling release breaks the build unexpectedly (new GCC/Qt)] → that is partly the point (early warning); the Qt 6.8 job stays green as a reference. If it becomes noisy, pin the container image digest.
- [llvmpipe lacks a feature we use (e.g. R32F render targets for picking)] → the pick code already falls back to the plate plane; the zoom self-test would then fail and tell us explicitly.
- [aqtinstall / Qt mirrors flaky] → action cache; retry once on failure.
- [macOS not tested on every PR] → accepted until the repo is public; labeled runs before merging platform-sensitive changes.

## Open Questions

- Exact Qt 6.8 patch version available in aqtinstall at implementation time (pin the newest 6.8.x).
