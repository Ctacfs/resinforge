# ResinTinker

Open-source (AGPL-3.0-or-later) MSLA resin slicer. C++20 / Qt 6 / CMake.
Product principles, scope and stack live in `openspec/config.yaml` — read it before planning work.

## Workflow

- Spec-driven via OpenSpec: `/opsx:propose` → user reviews → `/opsx:apply` → `/opsx:archive`.
- Current behavior is described in `openspec/specs/`; in-flight work in `openspec/changes/`.
- One OpenSpec change = one branch = one PR. Conventional Commits.
- Never install system packages or change global config without asking the user first.
- The OpenSpec CLI version is pinned in `mise.toml`.

## Architecture rules

- Core libraries (`src/core`, formats, hollowing) must not depend on Qt GUI/Quick.
- The UI thread never does heavy work: slicing, hollowing, file I/O run in workers with progress and cancellation.
- Network features are opt-in, off by default; the app must work fully offline.
- Performance targets are requirements: add a benchmark when touching hot paths.
- No continuously running QML animations (BusyIndicator, infinite animations) while the user may navigate: on
  Wayland they break the viewport's per-frame SpaceMouse updates (frames only every 100 ms). Show progress as text.

## Build

Requirements: CMake ≥ 3.24, Ninja, a C++20 compiler, Qt ≥ 6.10 (Core, Gui, Widgets, Quick, QuickControls2,
Concurrent, ShaderTools; `qt6-wayland` on Linux), GoogleTest (fetched automatically if not installed),
optional libspnav for the SpaceMouse.

```sh
cmake --preset dev && cmake --build --preset dev && ctest --preset dev           # Debug + ASan/UBSan
cmake --preset release && cmake --build --preset release && ctest --preset release
build/release/src/app/resintinker [model.stl]
```

- Qt logs go to journald when not attached to a terminal; use `QT_FORCE_STDERR_LOGGING=1`.
- Running the ASan build of the GUI: `ASAN_OPTIONS=detect_leaks=0` (Qt/driver leak noise).
- Compare graphics backends with `QSG_RHI_BACKEND=vulkan|opengl`.
- Synthetic test meshes: `build/release/tools/genmesh/resintinker_genmesh [--handle] <triangles> out.stl` (`--handle`: asymmetric sphere with a box).
- Put large local models in `test_models/` (git-ignored).

Development options of the app (also usable for automated checks):
- `--grab <png>`: screenshot once the model is shown, then quit.
- `--bench-orbit <seconds>`: orbit continuously, print load time and frame statistics, quit.
- `--self-test-zoom`: send wheel events over the model and empty space, log the picks, quit.
- `--self-test-preferences <png>`: open the Preferences window, apply one change and revert another, screenshot it, quit.
- `--self-test-transform <png>`: scripted move/rotate/scale/Apply/undo on the model, volume check, zoom pick on the
  transformed model, no vertex re-upload; screenshot with the model out of the volume; exit 0/1.
- `--self-test-scene <png>`: adds the given model twice; checks free-spot placement, click selection in the
  viewport, double-click orbit center (on the surface, camera unmoved, marker; right double-click to the selection
  or plate center), per-model transforms, duplicate
  (time, no upload), delete/clear + undo, arrange; exit 0/1.
- `--self-test-gizmo <png>`: scripted gizmo drags (move with a pause, Esc cancel, 45° Z ring turning in place, uniform scale, body
  drag); checks values, one undo step per drag, no vertex upload; prints the slowest update; exit 0/1.
- `--self-test-printers <png>`: creates/switches/edits/exports/imports/deletes printer profiles in the
  `--profiles-dir`; checks plate and volume update, timing, no vertex upload; screenshot of the manager; exit 0/1.
- `--self-test-resins <png>`: Slice panel without models: edit without saving, invalid edit, Save as, best-for
  ordering and printer re-sort, pending edits per profile and persisted, PrusaSlicer import, delete; exit 0/1.
- `--self-test-slice <png>`: slices the given model, checks layer count and a layer's area against the analytic
  value, the layer preview (viewport slider, wheel, time to a layer vs the timing model, 3D clip kept), statistics on resin edits, `.pwma` export + read back, Open in UVtools
  with a fake UVtools script (not found, cache file, reuse, cache limit), outdated state (export blocked), cancel,
  empty plate; exit 0/1.
- `--self-test-auto-slice <png>`: slicing on entering the Slice mode, typing does not slice and Enter does, two quick
  changes slice once, cancel holds ("Not sliced"), Export disabled while slicing, result shared with the island check
  both ways, performance overlay numbers, a ▲ click on a field; exit 0/1.
- `--self-test-project <png>`: save/reopen (placement, resin edits, modified marker and undo), bundle, missing
  and changed linked files with Locate, resin checksum warning, then a recovery copy and a simulated crash;
  `--self-test-recovery <png>` is the next start (restore offer, restore); exit 0/1.
- `--self-test-supports <png>`: Supports mode on an asymmetric sphere: a real click goes to the support tool, columns
  by rays from below (first lifts the model), click selects a support, model-only placement, bridge, Ctrl+click,
  Delete + undo, tilt mark, slicing shows raft and stems, lift re-applied, project round trip, braces on long trunks
  (+ undo), negative raft chamfer, collapsible profile sections; exit 0/1.
- `--self-test-view <png>`: View block on an asymmetric sphere with supports: panel buttons, three model states by
  pixel, hidden models not clickable, clicks through hidden supports, slice not outdated by view changes,
  persistence, no vertex upload; exit 0/1.
- `--self-test-home <png>`: started without a model (the runner puts `sphere.stl` and `handle.stl` next to the
  screenshot): Home on start, Open leaves it and records models, previews and details, project preview and summary,
  Back to the plate without upload, hover details, model card click, missing file, cache; exit 0/1.
- `--self-test-panels <png>`: side panels on their sides, Ctrl+[ / Ctrl+] and tab click (viewport width, no upload, H
  still works collapsed, persistence); layer preview rulers (plate width of the result, cursor readout in mm, finer
  ticks when zoomed); exit 0/1.
- `--self-test-viewport-tools <png>`: layer range clip (cap pixel from the top, picking through the cut, no upload),
  section under the cursor (area vs. the layer contour, 50 ms budget, switch, hidden by the wheel), view cube (Top,
  Front, edge click, orbit center kept), clip reset for a new file; exit 0/1.
- `--self-test-export-checks <png>`: Checks section in the Slice mode on a sphere: clean slice all ✓ (Export opens the
  save dialog at once), lifted model's island ⚠ with the export confirmation (Cancel, Export anyway), minimum island
  size change without slicing, click to Supports (island framed, islands shown at once), model beyond the edge ⚠ and
  click to Transform with it selected; exit 0/1.
- `--self-test-support-editing <png>`: automatic island check (quiet period, sphere bottom island, supported, jump,
  min size, off), Apply to selected + undo, tip drag (one undo step, cancel), G move with Enter/Esc, overhang tint
  by pixels from below; exit 0/1.
- `--self-test-tree-supports <png>`: active support, E (too far, bridge, branch angles, one undo step per branch),
  contact drag keeps the trunk, trunk drag keeps the contacts, steep warning, Free edit node drag with clamp, branch
  removal with X, G moves a tree, slicing includes branches; exit 0/1.
- `--self-test-hollow <png>`: sphere on the plate: Hollow on + undo, Select click (model, no hole) and Add hole tool (H, Esc,
  reset on leaving the mode), hole and channel previews match the click, X removes the hole, never the model (X for models only in Transform), trapped resin check (closed, a side hole opens it),
  hole click/X/undo, drag (one undo step), tilt with the handle (30°, 80° limit, Reset direction), holes follow a rotation, bottom hole + E channel, ring in a sliced layer,
  infill (defaults, estimate, undo, strut clamp, lattice in a sliced layer), Through hole (depth ≈ wall, preview,
  offset), Hollow off (hole still cut in a sliced layer, not-found note), project round trip; exit 0/1.
- `--profiles-dir <dir>`: profiles root with `printers/`, `resins/` and `supports/` (GUI tests always pass an isolated one).
- `--recovery-dir <dir>`: crash-recovery copies and the session lock (GUI tests always pass an isolated one).
- `--copies <n>`: duplicate the first loaded model to n copies and arrange them (use with `--bench-orbit`).
- `--config <file>`: use this settings file instead of `~/.config/ResinTinker/ResinTinker.conf`
  (GUI tests always pass an isolated one; use it for manual experiments too).

## CI

GitHub Actions, `.github/workflows/ci.yml`. All actions are pinned by commit SHA (Dependabot updates them).

| Job | What | When |
|---|---|---|
| `linux-arch` | Arch container, `dev` preset (ASan/UBSan), unit + GUI smoke tests under Xvfb (llvmpipe) | push to `main`, PRs, manual |
| `linux-qt-min` | Ubuntu 24.04 + Qt 6.10 (minimum supported), `release`, unit tests | push to `main`, PRs, manual |
| `windows` | MSVC + Qt 6.10, `release`, unit tests | PRs, manual |
| `macos` | Apple Clang + current Qt, `release`, unit tests | manual, or PRs labeled `ci:macos` |

- Releases: `.github/workflows/release.yml` (AppImage, Arch PKGBUILD check, Windows installer + portable ZIP; draft
  release on a `v*` tag, dry run by hand or on PRs touching `packaging/`); see `docs/releasing.md`.
- CI builds with `-DRESINTINKER_WARNINGS_AS_ERRORS=ON`.
- Check for CI with `resintinker::test::onCi()` (`tests/core/test_env.hpp`) or `onCi()` in self-tests, never
  `std::getenv` (MSVC C4996 is an error with warnings as errors).
- Speed budgets are not enforced on CI (`CI` is set by GitHub Actions): self-tests only log timings and wait 10×
  longer. Run both suites locally before pushing; that is where performance is checked.
- Windows/macOS triggers are limited because the repo is private (paid minutes). When it becomes
  public, remove the `if:` on `windows` and run `macos` on every PR.
- GUI smoke tests locally (they open windows unless run headless):
  ```sh
  cmake --preset release -DRESINTINKER_GUI_TESTS=ON && cmake --build --preset release
  env -u WAYLAND_DISPLAY QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 \
      xvfb-run -a -s "-screen 0 1600x1000x24" ctest --preset release -L gui
  ```

## Layout

- `src/core` — geometry, mesh, STL I/O, camera math. No Qt. Unit-tested in `tests/core`.
- `src/input` — SpaceMouse abstraction (libspnav backend on Linux). Qt Core only.
- `src/project` — project files (`.rtproj`): ZIP via miniz (fetched, pinned by hash), `project.json`, linked
  path resolution, profile checksums/diffs. Qt Core only. Tests in `tests/project`. App: `ProjectController`
  (QML `Project`: save/open/bundle workers, modified state, recent, profile warnings, recovery). Scene objects
  carry a `ModelSource` (path, SHA-256, embedded bytes); missing project models live in `SceneController`.
- `src/settings` — `SettingsStore`: typed load/save/validation over QSettings. Qt Core only. Tests in `tests/settings`.
  Display units: `src/core/units.hpp` (mm/inch, mm/s/mm/min, steps); `Preferences` converts for QML and
  `NumberField.unitKind` ("length"/"speed") shows and takes the display unit — values stay mm and mm/s everywhere.
  Navigation settings structs and the input → camera mapping live in `src/core` (`navigation.hpp`).
  The project was called ResinForge up to 0.1.0-alpha.5: `settings/legacy.hpp` copies its settings, profiles and
  recovery copy on the first start; `.rfproj`, the `resinforge-project` format and `resinforge.` INI lines are
  still read. Keep these until 1.0.
- `src/core/scene.hpp` — models on the plate (ids, shared meshes, selection, snapshot undo/redo, bounds cache);
  `layout.hpp` — free-spot search and row arrangement.
- `src/core/printer.hpp` — printer profile (screen, build height, output format, unsupported resin options with the
  option used instead — everything about how the printer runs a resin lives here —, validation; `printerAdjusted` in
  `printstats.hpp` gives the resin as the printer runs it, `layerMotionSeconds` the two-stage lift/retract time);
  `resin.hpp` — resin profile (field table drives validation, JSON and UI); `prusa_ini.hpp` — PrusaSlicer INI
  import/export (printers and SLA materials). `src/settings/profilestore.hpp` — generic built-in + user JSON
  profile store (`printerprofilestore.hpp`, `resinprofilestore.hpp`). App: `PrinterController` (QML `Printers`),
  `ResinController` (QML `Resins`: effective = stored + pending edits), `qml/PrinterSelector.qml`,
  `qml/PrinterManager.qml`, `qml/SlicePanel.qml`.
- `src/core/slicer.hpp` — slicing (world-space triangles, per-layer buckets, scanline nonzero winding, size
  compensation as a second pass over capsules around the outline segments merged with `LayerImage::maxOf`/`minusOf`, coverage
  AA, thread pool, stop token); `layerimage.hpp` — RLE layers; `printstats.hpp` — time/volume (`elapsedSeconds`: time to each layer). App:
  `SliceController` (QML `Slicing`: job, outdated fingerprint, stats, `layerInfo` with the time to a layer; `autoSlice`
  bound to the Slice mode: debounced slicing when not current, `held` after a cancel/failure; `adopt()` takes the
  island check's slice (and islands) with the same fingerprint, and the check reuses a current Slice result and its
  islands; every slice job also finds islands for `checks` — the Checks section before export, `goToCheck`),
  `LayerPreviewItem` (QML `LayerPreview`; its layer slider is `LayerRangeSlider.qml` in single mode on the viewport's
  right edge; rulers `qml/LayerRulers.qml`).
- `src/core/formats/registry.hpp` — output format registry (`FormatInfo`: extension, printers, versions, default,
  experimental; `FormatWriter` per family, `findFormat`/`writerFor`/`versionFor`); a printer profile's
  `outputFormat` + optional `formatVersion` pick the writer. `formats/anycubic.hpp` — Anycubic binary family
  writer/reader, file versions 515–518 (port of UVtools' `AnycubicFile`, PW0 RLE, machine table per extension);
  layout notes in `docs/formats/anycubic.md`. `formats/ctb.hpp` — Chitu CTB writer/reader, versions 2–4 (port of
  UVtools' `ChituboxFile`, 7-bit RLE, key 0; the reader undoes ChiTuBox's XOR keystream), notes in
  `docs/formats/ctb.md`. Options a file version cannot store: `FormatInfo::unsupportedFor`, merged into the profile's
  by `formats::effectivePrinter()` (use it wherever unsupported options apply; `kForcedZero` = value 0). Shared layer
  walk with mirroring: `src/core/src/formats/exportwalk.hpp`. Built-in printers: `core::builtinPrinters()` (Mono 4K +
  experimental Anycubic family + Elegoo Mars 2 Pro). Export job: `SliceController::exportFile`; "Open in UVtools":
  `SliceController::openInUvtools` (reuses the last written file of the current result, else writes to
  `<cache>/uvtools`, keeps 10), `src/app/externaltools.h` (UVtools locator, detached start), path in
  `Preferences.uvtoolsPath` (`tools/uvtoolsPath`, Preferences → External tools, `qml/ToolsPage.qml`).
- `src/core/bvh.hpp` — BVH ray casts (cache per mesh, built in workers); `support.hpp` — supports (tips in mesh
  coordinates on `SceneObject::supports`, plate raft/lift in `SceneState::plate`), geometry (columns,
  model-to-model, bridges, raft with a signed chamfer, cross braces per model (`planBraces`/`buildBraces`, built with the raft); trees: trunk top stored apart from the contact point and shared with the main tip's cone end, branches with node depths,
  `planBranch` for E, steep flags), validity and picking by part; `buildSupportChunk` + `buildRaft` for incremental
  rebuilds. `src/settings/supportprofilestore.hpp` — support profiles.
  App: `SupportController` (QML `Supports`: Place/Edit tools, selection, profiles, geometry cache, CPU picking via
  `ViewportItem::rayAt`; geometry cached in 64-support chunks; ordered selection whose last element is active; Place/
  Edit/Free edit tools; drag by part (tip, trunk, Free edit handles), E, G move, Apply to selected through
  `Scene::setSupports` gestures; Free edit handles drawn by the renderer like the gizmo),
  `qml/SupportPanel.qml`; `src/core/islands.hpp` — island detection on a slice result; App: `IslandController`
  (QML `Islands`: debounced background slice + detection in the Supports mode, the last slice reused when only
  the minimum size changes, markers drawn with the depth test
  after opaque models, jump to an island; while re-checking the last result stays greyed, its markers anchored to their
  models via `src/core/markers.hpp`); support meshes are extra `RenderItem`s with a style (not counted
  as model uploads) and extra slice objects.
- `src/core/hollow.hpp` — hollowing: `HollowState` on `SceneObject::hollow` (wall, drain holes with channels, tips in
  mesh coordinates, `InfillSettings`), hole/channel cylinders, `hollowLayers` (3D cavity on a ~0.1 mm grid from the layer stack, hole
  cutting (`cutHoles` alone for models with holes but without Hollow), infill lattice (`insideLattice`/`latticeRow`, anchored to the model's world bounds, kept only where supported
  from below on the grid), trapped resin by union-find); the slicer rasterizes hollowed objects on their own and merges them
  (`LayerImage::maxOf`). `resolveHoleDepth`/`resolveHoles`: Through depth (17 disc samples: first exit from the
  material, or with Hollow the first point farther than the wall via `Bvh::closestPoint`), resolved wherever cylinders
  are needed (slicer via `SliceInput::bvhs`), never stored.
  App: `HollowController` (QML `Hollow`: target model, Select/Add hole tools, Manual/Through + offset, resolved depth cache, hover previews (hole, channel from the mouth), hole place/select/drag/X/E, hole
  display items in the Drain holes view category, background coarse trapped check), `qml/HollowPanel.qml`.
- `src/core/viewsettings.hpp` — View block state (per-category visible/semi-transparent/hidden, opacity); stored
  by `SettingsStore` (`view/*`), exposed by `Preferences` (applied and saved immediately). `RenderItem` has a
  category; the renderer draws opaque items, then the semi-transparent ones back to front with a blended pipeline,
  and skips hidden ones in drawing and picking. App: `qml/ViewBlock.qml`, Plates block in `qml/ScenePanel.qml`.
- Viewport tools: layer range clip (`ViewportItem` clip properties, `ViewportItem::viewClip()` for CPU picking via
  `core::castRay(..., ZRange)`; shaders discard outside the range and paint back faces of models as the cap),
  `qml/LayerRangeSlider.qml`; section under the cursor (`src/core/contours.hpp`: plane contours and area; background
  job per hovered layer, lines drawn on top); `qml/ViewCube.qml` (Canvas from `viewBasis`, `turnView` animates
  `OrbitCamera::turnTo`).
- `src/core/gizmo.hpp` — transform gizmo geometry, screen-space hit test and drag math (Qt-free).
- `src/core/placement.hpp` — model placement (base matrix + editable rotation/scale/position), world bounds,
  build volume check; `history.hpp` — snapshot undo/redo. The mesh is never modified by transforms.
- Home screen: `src/core/thumbnail.hpp` (CPU preview renderer, Qt-free); `src/app/previews.h` (placed meshes → PNG);
  `RecentList` (`src/app/recentlist.h`: `[{path, used}]` in `state/recentProjects` / `state/recentModels`, 30 each);
  `HomeController` (QML `Home`: cards, details, one preview worker, cache in `<cache>/home` keyed by SHA-1 of the
  path, renewed on size/mtime change); `qml/HomeScreen.qml`, `qml/HomeCard.qml`; `Main.qml` `homeVisible` (shown on
  start without a file and outside self-tests; any mode leaves it). Projects store `thumbnail.png` and a `summary`
  (`project::ProjectSummary`) on save.
- `src/app/processstats.h` — the app's memory and CPU use for the performance overlay (`qml/PerfOverlay.qml`, F12;
  GPU time from RHI timestamps, enabled on the window in `main()`).
- `src/app` — Qt Quick application, `QQuickRhiItem` viewport, shaders, QML. `SceneController` (QML `Scene`)
  owns the scene, file loading and the model list; `TransformController` (QML `Transform`) edits the single selected
  model. QML singletons are created in `main()` and must not be default-constructible (QML would otherwise
  construct its own instance instead of calling `create()`). Common panel (right): `qml/ScenePanel.qml`; side panels collapse via `qml/SidePanel.qml`; mode panels (left):
  `qml/*Panel.qml`.
- `tests/app` — GUI smoke tests (CTest, opt-in via `RESINTINKER_GUI_TESTS`).
- `packaging/` — desktop entry, AppStream metainfo, MIME type, icons (`icons/render.sh`), third-party notices,
  `linux/build-appimage.sh`, `arch/PKGBUILD`, `windows/resintinker.iss` + `.rc.in`; install rules in
  `cmake/Install.cmake`; version suffix `RESINTINKER_VERSION_SUFFIX` (`-dev` by default). Help → About:
  `qml/AboutDialog.qml`.
