# ResinForge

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

## Build

(to be filled in by the first implementation change)
