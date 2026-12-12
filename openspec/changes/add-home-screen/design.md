# Design

## Context

- Mode bar in `Main.qml`: "Open…" tool button, then Transform / Hollow / Supports / Slice (`mode` property, Ctrl+1–4).
- Recent projects: `ProjectController` keeps a plain path list in `state/recentProjects` (File → Open Recent, 10).
- Models are loaded by `SceneController` (STL reader in core, worker threads); nothing remembers model files.
- `.rfproj` is a ZIP with `project.json` and `models/`; reading `project.json` alone is cheap.
- Rules: the UI thread never does heavy work; no continuously running QML animations.

## Goals / Non-Goals

**Goals:** Home opens instantly (cached previews; < 100 ms to show the cards); previews appear as they are rendered;
no change to how modes, Open and projects work otherwise.

**Non-Goals:** see the proposal.

## Decisions

1. **Home is a page, not a mode.** `Main.qml` gets `homeVisible`; the Home button sets it, any mode button or Ctrl+1–4
   clears it. While it is visible the viewport item stays alive but hidden (no re-upload when going back), the side
   panels are hidden, and SpaceMouse input is ignored. Start-up: visible unless a file was given on the command line
   or a self-test runs (self-tests that need Home pass `--self-test-home`). The crash-recovery offer still appears on
   top; restoring goes to Transform.
2. **CPU preview renderer** (`core::renderThumbnail(triangles, size, options) → RgbaImage`): orthographic view from
   the same direction as the default camera, fit to the bounds with a margin, z-buffer, Lambert shading with the
   viewport's model colour, transparent background. Every triangle is drawn (skipping triangles left holes in an 8 M
   triangle model). Budget: ≤ 150 ms for 1 M triangles at 256 × 192 on the dev machine (benchmark).
3. **Model previews and details** are cached in `<cache>/home/<sha1(path)>.png` + `.json` (size, mtime, triangles,
   bounds). A cache entry is valid while the file's size and mtime match. Jobs run on one worker thread, newest
   cards first; a missing file gives no job.
4. **Project previews**: on save, the scene's models (as placed, without supports) are rendered on the save worker and
   written as `thumbnail.png`; `project.json` gains `summary` {models, printer, resin, printSeconds, layers} (print
   values only when the slice result was current at save time). `HomeController` reads only these two entries (no
   model data) on a worker and caches them like model details.
5. **Recent lists**: `[{path, used}]` JSON in `state/recentProjects` and `state/recentModels` (ISO times); a plain
   string list from older versions is read as entries without a time. Up to 30 each; the File menu shows the first 10
   projects. Models are recorded when a file is added from disk (Open, drop, Home card, command line) — not when a
   project brings its models.
6. **Cards** are a `GridView` per column with fixed card size (270 × 232: 262 × 196 preview + name; previews rendered
   at 524 × 392 for HiDPI); the overlay is a
   plain `Rectangle` shown on hover (no animation). Right click opens a `Menu`.

## Risks / Trade-offs

- Big STL files take a while to preview the first time (load + render on a worker); the placeholder shows "…".
- Cache folder grows with many models → entries not in the recent lists are removed on start.
