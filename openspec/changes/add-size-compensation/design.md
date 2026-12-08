# Design

## Context

The slicer cuts every triangle at the layer height into a segment, orients it counter-clockwise around the solid
(from the triangle normal) and rasterizes the layer with nonzero winding, S sub-rows per pixel row and exact
horizontal coverage. Segments are not chained into loops (robust for imperfect meshes).

## Decisions

### D1. Offset as a band of capsules (no loop chaining)
The offset of a region F by a distance r is F ∪ (∂F ⊕ disc r) for growing and F \ (∂F ⊕ disc r) for shrinking. The
outline ∂F is exactly the set of layer segments, so the band ∂F ⊕ disc r is the union of capsules (rectangle along
each segment plus half-discs at its ends, ~14 edges, counter-clockwise). The rasterizer runs a second pass over the
capsules (nonzero union) into a band mask B; the layer becomes max(F, B) when growing and min(F, 1 − B) when
shrinking. This needs no loop chaining, works on non-manifold meshes and yields round joins (the true Euclidean
offset). Horizontal segments, skipped for the fill, are kept for the band. Radii are in mm and converted per axis,
so non-square pixels stay correct.

### D2. Per-layer distance
r(layer) = xy − (layer < bottom layers ? elephantFoot : 0). r = 0 skips the band pass, so the default costs nothing.
Hollowed objects are rasterized on their own (then hollowed, cut and merged); the band is applied to their outer
rasterization before hollowing, so the wall is measured from the compensated surface. Drain holes are cut after it
and keep their nominal size.

### D3. Where the values live
In the resin profile (they depend on the resin and its exposure), next to the layer settings, validated like the
other fields and stored in JSON (missing in older files = 0). PrusaSlicer keeps similar values in the printer
(`absolute_correction`, `elephant_foot_compensation`); the importer does not map them (different meaning per printer).

### D4. Performance
Capsule edges per layer ≈ 14 × segments, but each spans only 2r in height, so the sub-row sweep adds little. Budget:
slicing with compensation ≤ 1.5 × the time without it (benchmark on the 1M-triangle mesh).

## Risks / Trade-offs

- Shrinking deletes features thinner than 2r (thin support tips at large negative values); this is what the resin would
  do and the user sees it in the layer preview.
- max/min of anti-aliased coverages is exact for the band edge and approximate where the band and the original edge
  cross within one pixel (sub-pixel error).
