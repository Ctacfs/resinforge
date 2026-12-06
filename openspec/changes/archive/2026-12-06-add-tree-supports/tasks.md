## 1. Core

- [x] 1.1 Data model: `SupportBranch`, `Support::trunkTop` and `branches`; profile fields `branchDiameter` and `maxBranchAngle` in the field table and built-in profiles (defaults for missing keys); tests
- [x] 1.2 Geometry: trunk from the trunk top (the main tip's cone ends there), branches, steep flags, active and steep meshes, validity rules (nodes below the foot, branch below its node, model intersection of branches); tests including a tree sliced into the expected layers
- [x] 1.3 Automatic node height for a new branch (D3) with the "too far" rejection; tests
- [x] 1.4 Picking by part (tip, trunk, branch, base; branch index); tests
- [x] 1.5 Benchmark: 1,000 supports × 3 branches, add a branch and move a node under 5 ms (release); record in `docs/perf/supports.md`

## 2. Files

- [x] 2.1 Project JSON: trunk tops and branches; round-trip test with dragged tips and trees
- [x] 2.2 Support profile JSON and import with the new fields; test for a file without them

## 3. App

- [x] 3.1 Ordered selection and active support; placing selects the new support; active color in the renderer; steep and active meshes drawn
- [x] 3.2 Drag by part in Edit: tip drag freezes the trunk, trunk drag moves the trunk; G moves whole trees
- [x] 3.3 E mode: ghost tip and branch, rejection message, one undo step per branch, Esc/right button/Tab leave
- [x] 3.4 Free edit tool: Tab cycle, handles drawn on top, node and trunk top drags with clamps, branch selection and X removes a branch
- [x] 3.5 Panel: tool row with Free edit, steep count, hints for E and Free edit, profile fields
- [x] 3.6 After the first manual check: Ctrl+1/2/3 mode shortcuts with tooltips, larger Free edit handles, the main tip's cone end and the trunk top merged into one point (trunk top free up to 0.5 mm below the contact)

## 4. Checks and docs

- [x] 4.1 GUI self-test `--self-test-tree-supports`: active color by pixel, tip drag keeps the trunk, trunk drag keeps the tips, E adds branches (angle, too far, bridge), Free edit node drag with clamp and undo, branch removal, G moves a tree, steep warning, slice includes branches, project round trip
- [x] 4.2 README, CLAUDE.md (self-test option, layout)
- [x] 4.3 Manual check by the user
