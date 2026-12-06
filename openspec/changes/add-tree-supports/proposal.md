# Proposal

## Why

Today a support is a column (tip plus a vertical stem directly under it) or a bridge. Artistic prints (figures,
hair, fingers, capes) need many contact points close together; with columns each one costs its own stem and raft
footprint, and the stems crowd each other. Tree supports let several contact points share one trunk. The user
also asked to drag parts of a support independently: the tip moves only the contact point, the stem moves only the
stem, and G keeps moving the whole support. Both need the stem position stored separately from the contact point.

## What Changes

- A support gets a **trunk**: a straight vertical stem whose top position is stored on the model separately from
  the contact point. A short connector joins the tip cone to the trunk top when they are not aligned.
- **Branches**: extra tips joined to the trunk at a node by a straight branch. **E** with an active support, then
  clicks on the model, adds branches; the node height is chosen automatically (highest point where the branch is
  not steeper than the profile's maximum angle). E stays active until Esc.
- **Active support** (as in Blender): the last selected or last placed support, drawn in its own highlight color;
  E grows branches from it. Placing a support makes it the selected and active one.
- **Drag by part** in Edit: dragging a tip moves only that contact point (the trunk stays; the connector/branch
  tilts); dragging a trunk moves the trunk horizontally (contact points stay). G still moves whole supports.
- **Free edit tool** (third tool next to Place and Edit): branch nodes and trunk tops are shown as handles and can
  be dragged up and down along the trunk; a branch end can be selected and removed with X.
- **Steep warning**: a connector or branch steeper than the maximum angle is drawn in a warning color but still
  printed (unlike invalid supports, which are red and excluded).
- **Support profiles**: new fields branch diameter (Light 0.6 / Medium 0.7 / Heavy 1.0 mm) and maximum branch
  angle (45° from vertical).
- Project files store trunk tops and branches.

## Capabilities

### New Capabilities
- None.

### Modified Capabilities
- `supports`: support types (trunk, connector, branches), Place/Edit tools (drag by part, active support), new
  requirements for branches with E, the Free edit tool and the steep warning; profiles, G move, following the
  model, history and performance cover branches.
- `project-files`: supports in projects include trunk tops and branches.

## Non-goals

- Angled trunks (a future option) and curved or smoothed trunks (not planned: they lose stiffness).
- Automatic tree generation, automatic branch merging between different supports, branches of branches.
- Branches on bridges.
- Migration of supports from earlier builds (no such projects exist).
- Networking: none; the change is fully offline.

## Impact

- `src/core/support.hpp/.cpp`: data model, geometry, validity, picking; `scene` operations for branches.
- `SupportController`, `SupportPanel.qml`, viewport routing and rendering of handles and highlight colors.
- `src/settings/supportprofilestore`, built-in profiles; `src/project` (JSON for supports).
- Tests: core geometry and picking, profiles, project round trip, a GUI self-test, a benchmark.
