## 1. Core

- [ ] 1.1 `SupportParams`: brace fields with Light/Medium/Heavy values; `SupportField::group`; validation
- [ ] 1.2 Signed `raftChamfer` (−10..10) in `SupportPlate::clamp` and `buildRaft` with the 0.5 mm bottom limit
- [ ] 1.3 `buildBraces`: trunk spans, grid pairing with link limits, bays with X diagonals, model clearance by BVH
- [ ] 1.4 Unit tests: pairing, link limit, bay count/height, short trunks, model clearance, determinism, signed
      chamfer outline, brace build time for 2,000 supports

## 2. App and projects

- [ ] 2.1 `SupportController`: brace mesh per model rebuilt with the raft, drawn as stems, not pickable, sliced
- [ ] 2.2 Fields with their group to QML; `SupportPanel.qml`: `PanelSection` per group and for Raft and lift,
      expanded state saved; "Raft height" label; chamfer field allows negative values
- [ ] 2.3 Projects: brace keys saved; missing keys → `braceMaxLinks = 0`
- [ ] 2.4 GUI self-test: braces between two long trunks (pixels or mesh), none for short ones, undo, sections
      collapse and persist, negative chamfer in a sliced first layer, old-project round trip without braces

## 3. Docs and release

- [ ] 3.1 README, CLAUDE.md
- [ ] 3.2 Manual check by the user
- [ ] 3.3 After merging: `0.1.0-alpha.2` (metainfo release entry, PKGBUILD `_tag`), tag, draft release
