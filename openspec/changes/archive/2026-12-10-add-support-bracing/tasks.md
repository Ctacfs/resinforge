## 1. Core

- [x] 1.1 `SupportParams`: brace fields with Light/Medium/Heavy values; `SupportField::group`; validation
- [x] 1.2 Signed `raftChamfer` (−10..10) in `SupportPlate::clamp` and `buildRaft` with the 0.5 mm bottom limit
- [x] 1.3 `buildBraces`: trunk spans, grid pairing with link limits, bays with X diagonals, model clearance by BVH
- [x] 1.4 Unit tests: pairing, link limit, bay count/height, short trunks, model clearance, determinism, signed
      chamfer outline, brace build time for 2,000 supports

## 2. App and projects

- [x] 2.1 `SupportController`: brace mesh per model rebuilt with the raft, drawn as stems, not pickable, sliced
- [x] 2.2 Fields with their group to QML; `SupportPanel.qml`: `PanelSection` per group and for Raft and lift,
      expanded state saved; "Raft height" label; chamfer field allows negative values
- [x] 2.3 Projects: brace keys saved; missing keys → `braceMaxLinks = 0`
- [x] 2.4 GUI self-test: braces on long trunks (sliced meshes), none for short ones, removal + undo, sections
      collapse and are remembered, negative chamfer narrows the raft bottom; old projects without braces and the
      collapsed-section setting are covered by the project and settings unit tests

## 3. Docs and release

- [x] 3.1 README, CLAUDE.md
- [x] 3.2 Manual check by the user
- [ ] 3.3 After merging: `0.1.0-alpha.2` (metainfo release entry, PKGBUILD `_tag`), tag, draft release
