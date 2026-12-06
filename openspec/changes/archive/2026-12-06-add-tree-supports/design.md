# Design

## Context

See proposal.md and the delta specs. Supports today (`src/core/support.hpp`): `Support {id, kind, a, b, params}`
with tips in mesh coordinates; `resolveSupport` builds a `BuiltSupport` (contact, tip end, foot, model-to-model
hit) and `buildSupportGeometry` turns all supports of an object into meshes split by part and state (tips, stems,
selected, invalid). Edits go through `Scene::setSupports` (gestures = one undo step). Picking is CPU capsules
(`pickSupport`). The support tool lives in `SupportController` (Place/Edit, tip drag, G move).

## Goals / Non-Goals

Goals: trunks stored apart from contact points, branches with E, drag by part, active support, Free edit of node
heights, steep warning; one frame per edit with 1,000 supports × 3 branches. Non-goals: see proposal.

## Decisions

### D1. Data model
```cpp
struct SupportBranch { SupportTip tip; double nodeDepth; };   // mm below the trunk top (world vertical), >= 0
struct Support {
    SupportId id; SupportKind kind; SupportTip a; SupportTip b; SupportParams params;
    std::optional<Vec3d> trunkTop;          // mesh coordinates; nullopt: at the end of tip a's cone
    std::vector<SupportBranch> branches;    // columns and model-to-model only
};
```
`nullopt` keeps a fresh column exactly as today and lets "Apply to selected" with another tip length move the
trunk top with the cone. Dragging a tip or a trunk sets `trunkTop` explicitly. Trunk tops are model points (like
tips), so moves and rotations about Z need nothing, and a tilt rebuilds the trunk vertically from the same model
point. Node depths are measured along the world vertical from the trunk top, so they survive a tilt unchanged.
Alternative (nodes as model points) rejected: after a tilt they would leave the vertical trunk.

### D2. Geometry
`BuiltSupport` gains the world trunk top, the end of tip `a`'s cone at the trunk top (one point; a moved trunk top
re-aims the cone from the contact, `tipSteep` when steeper than the maximum angle; a trunk top less than 0.5 mm below
the contact is invalid) and a list of built
branches (tip contact, tip end, node, radius, steep flag). The trunk runs from the trunk top down to the foot (raft,
or the model below for model-to-model, found from the trunk top as today). Branch radius = branchDiameter / 2. A segment is **steep** when its angle from the vertical exceeds
`maxBranchAngle` (+0.5° tolerance so automatically placed nodes are never flagged).

`SupportGeometry` gets `activeTips`/`activeStems` (the active support) and `steep` (steep main tips and branches
of valid supports). All of them except `invalid` are sliced. The renderer gives each its color: normal, selected,
active (brighter yellow-orange, as in Blender), steep (magenta: orange is the selection color), invalid (red). Branch tips go to the tips mesh; branches to
the stems mesh, so the View block's tip/stem visibility applies to them.

Validity: a support is invalid as today, plus when a node lies below the foot (model-to-model trunk shortened by a
tilt) or a branch starts below its node. Branches take part in the existing model-intersection check.

### D3. Automatic node height (E)
For a new tip with cone end `P` and trunk axis at horizontal distance `d` from `P`:
`nodeZ = min(trunkTopZ, P.z − d / tan(maxAngle))`. Rejected when `nodeZ` is below the trunk's foot plus the base
height (+ a 1 mm margin), with the message "too far from the trunk". `d < stem radius` (tip right above the trunk)
puts the node at `min(trunkTopZ, P.z)`. Stored as `nodeDepth = trunkTopZ − nodeZ`.

### D4. Picking by part
`SupportPick` gains `part` (`Tip`, `Trunk`, `Branch`; the base counts as the trunk) and `branch` (−1 for tip `a`, index for
branches; bridge end `b` keeps today's handling). Edit maps `Tip` → contact drag of that tip, `Trunk`/`Base` →
trunk drag, `Branch` → select only. Free edit handles are picked first, in screen space (nearest handle
within 8 px), like the gizmo.

### D5. Drag by part
- Tip drag: ray cast on the owner model (as today); the tip moves, `trunkTop` is frozen to its current world value
  converted to mesh coordinates on the first move, so the trunk stays.
- Trunk drag: intersect the cursor ray with the horizontal plane through the trunk top at press time; the trunk
  top moves by the XY delta (converted to mesh coordinates); node depths and tips are unchanged.
- G (whole support): as today each tip is re-projected along the view direction; the trunk top (if explicit) and
  every branch tip move by the same offset and branch tips are re-projected too. A support with any tip that finds
  no surface stays and is counted.
All through `Scene::setSupports` gestures (one undo step, Esc/right button cancels).

### D6. Active support and E
`SupportController` keeps the selection ordered; the active support is the last element. Placing a support sets
the selection to `[new]`. E sets a `growing` state: hover shows the ghost tip plus a ghost branch to the computed
node (orange if rejected); a click adds the branch with `setSupports` (one step per branch, no gesture). Esc, the
right button or Tab leaves E.

### D7. Free edit tool
Handles (trunk top and nodes of selected supports) are small constant-size octahedra appended to the gizmo vertex
buffer and drawn on top like the gizmo. Dragging a handle moves it along the trunk: the vertical position is the
point on the trunk axis closest to the cursor ray. Clamps: node ≤ its branch's cone end − 0.5 mm and ≥ foot + base
height; trunk top ≥ highest node + 0.5 mm (moving the trunk top keeps the other nodes in place in world space, so
their depths are adjusted). Clicking a branch tip selects that branch (`selectedBranch` in the controller); X then
removes the branch.

### D8. Files
- Project JSON per support: optional `"trunkTop": [x, y, z]` and `"branches": [{"point": [...], "normal": [...],
  "depth": d}]`. There are no older projects with supports to migrate.
- Profiles: `branchDiameter` and `maxBranchAngle` join the support field table (validation 0.05–20 mm and
  10–80°), so JSON, the panel and "Apply to selected" pick them up; missing keys get the Medium values.

## Risks / Trade-offs

- [Geometry cost per edit grows with branches] → the per-support cache in `SupportController` already rebuilds only
  the changed supports; the benchmark covers 1,000 × 3 branches.
- [Steep parts may print badly] → shown in the warning color and counted, never silently dropped.
- [E node rule may not suit every case] → the node can be adjusted in Free edit right away.

## Open Questions

- None for now; angled trunks will reuse `trunkTop` plus a foot position later.
