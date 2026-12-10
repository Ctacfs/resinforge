# Design

## Context

Supports store their own `SupportParams` (profile values at placement); geometry is built per model in chunks of 64
supports, the raft per model from all column bases. Raft settings are plate-wide (`SupportPlate`) and stored in the
project. Profile fields are table-driven (`supportFields()`: JSON, project, UI, validation).

## Goals / Non-Goals

**Goals:** braces that make long trunks stiffer without manual work, user control over when and how many; a raft
edge that can slope either way; a profile panel that stays readable as fields are added.

**Non-Goals:** braces between different models, to bridges or to model-to-model supports; editing single braces
by hand (later, with Free edit); braces in the island check beyond what slicing gives (they are sliced like stems).

## Decisions

1. **Brace fields live in the profile, per support** (like every other field): `braceDiameter`, `braceMaxDistance`
   (mm between trunk axes), `braceMaxUnbraced` (mm of trunk without a brace), `braceMaxLinks` (braces per trunk, 0 =
   off). A pair uses the smaller distance/length/diameter of its two supports and each trunk's own link limit, so
   "placed supports keep their values" still holds and Apply to selected changes bracing too.
   Defaults: Light 0.5 mm / 10 / 10 / 2, Medium 0.6 mm / 10 / 10 / 2, Heavy 0.8 mm / 12 / 12 / 3.
2. **Which trunks:** valid columns standing on the raft or the plate (not on the model), trees included (their
   trunk). Braced span of a pair: from above both feet (base height) to below the lower trunk top (minus the brace
   diameter); only spans longer than the pair's `braceMaxUnbraced` get braces.
3. **Pairing:** a uniform grid over trunk positions; candidate pairs within the distance, sorted by length, added
   greedily while both trunks have links left. Deterministic (sorted by distance, then ids), so the same supports
   always give the same braces.
4. **Pattern:** the span is split into `n = ceil(span / maxUnbraced)` bays; each bay gets an X (two diagonal
   cylinders). Diagonals SHALL be no flatter than `braceMaxAngle` (default 45° from vertical, the smaller of the
   pair): when trunks are far apart the bays are made taller (`n = floor(span / (distance / tan(angle)))`), the
   angle winning over the unbraced length; with no room for one bay the pair is skipped (found in the user's
   check: short bays between distant trunks gave almost horizontal braces). Diagonals that would hit the model (BVH segment cast, both directions) are dropped; a pair whose
   diagonals all hit is skipped and does not use links.
5. **Where it is built:** braces depend on all columns of a model, so they are built per model next to the raft
   (`planBraces`/`buildBraces(supports, built, objects)`), rebuilt whenever the raft is. Pairing uses a uniform
   grid; a ray cast only for diagonals inside a model's world bounds; braces are 8-sided cylinders. Worst case
   measured (2,000 trunks 3 mm apart, all 37 mm long and braced, ~500k triangles): ~4 ms planning, ~14 ms in all,
   test budget 25 ms; most of it is writing the mesh, so ordinary models stay within the placement budget.
6. **Display and picking:** braces are drawn in the Support stems view category and are not pickable (a click
   passes through to what is behind). Sliced and exported with the supports.
7. **Signed chamfer:** `raftChamfer` from −10 to 10 mm. The bottom outline is the top outline offset by the chamfer;
   a negative chamfer is clamped so the bottom keeps at least 0.5 mm of radius beyond the support base. Existing
   projects keep their (positive) values.
8. **Old projects:** a support without the brace keys in `project.json` gets `braceMaxLinks = 0` (no braces), so
   reopening an old project slices the same layers. Profile JSON without them gets the Medium values (existing rule
   for new fields).
9. **Sections:** `SupportField` gets a `group` (tip, stem, base, bracing); the panel shows one `PanelSection` per
   group in that order, then Raft and lift as a `PanelSection`. Expanded state per section is saved in the
   settings (`ui/supportSections/<group>`).

## Risks / Trade-offs

- Many trunks close together could create dense braces → limited by the link count per trunk.
- Braces add triangles to slicing; cylinders with 8 sides keep the count small.
