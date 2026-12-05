# Tasks

## 1. Testable smoke checks

- [ ] 1.1 Make `--self-test-zoom` exit 1 unless all three wheel events produced picks and the first hit the model (expose the pick result via a signal); verify locally: exit 0 on a generated sphere, and exit 1 when the first wheel event is temporarily aimed at an empty corner (failure path)
- [ ] 1.2 Add `RESINFORGE_GUI_TESTS` option and `tests/app` CTest tests `gui.grab`, `gui.zoom`, `gui.bad-file` (mesh generated at test time); verify with `-DRESINFORGE_GUI_TESTS=ON` locally and that they are absent by default
- [ ] 1.3 Verify the GUI tests pass headless under `xvfb-run` with `QT_QPA_PLATFORM=xcb` and `LIBGL_ALWAYS_SOFTWARE=1` on the dev machine (software OpenGL path)

## 2. Workflow

- [ ] 2.1 Resolve current commit SHAs for `actions/checkout`, `actions/cache` (if used) and `jurplel/install-qt-action`, and the newest Qt 6.8.x available in aqtinstall; record them in the workflow with version comments
- [ ] 2.2 Write `.github/workflows/ci.yml` with the `linux-arch` job (container, pacman deps, `dev` preset + warnings as errors, unit + GUI tests under xvfb), `permissions: contents: read`, concurrency; verify the job passes on a pushed branch
- [ ] 2.3 Add the `linux-qt-lts` job (Ubuntu 24.04, Qt 6.8 via aqtinstall, libspnav-dev, release + warnings as errors, unit tests); verify it passes
- [ ] 2.4 Add the `windows` job (MSVC, Qt 6.8, release + warnings as errors, unit tests; trigger on PR/manual) and fix any portability errors/warnings without behavior changes; verify it passes on the PR
- [ ] 2.5 Add the `macos` job (Qt 6.8, release + warnings as errors, unit tests; trigger manual or label `ci:macos`) and fix portability issues; verify with one labeled or manual run
- [ ] 2.6 Add `.github/dependabot.yml` for GitHub Actions (weekly); verify the file validates (Dependabot shows it in the repo's Insights → Dependency graph)

## 3. Documentation and integration

- [ ] 3.1 Add a CI section to `CLAUDE.md` (jobs, triggers, how to run GUI tests locally, the `ci:macos` label, switching triggers when the repo goes public) and a CI badge to `README.md`; verify links render on GitHub
- [ ] 3.2 Integration check: open the PR, confirm all PR-triggered jobs are green and total wall-clock time is under ~15 minutes; record per-job durations in the PR description
