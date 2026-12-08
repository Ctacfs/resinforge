# Design

## Context

`DrainHole` has a fixed `depth` (mm, from the surface along the outward axis inward). Hole cylinders are built by
`holeCylinders()` and cut in `hollowLayers()`, which runs only for models with Hollow on. The cavity made by Hollow
exists only on the slicing grid (points farther than the wall from the surface); STL cavities are real mesh surfaces.

## Goals / Non-Goals

**Goals:** holes on any model; a Through depth that reaches the first inner surface with any point of the bottom
disc; the same depth in the preview, the viewport, the trapped check and the slices.

**Non-goals:** detecting whether an STL is "hollow" (holes simply cut what is there); the trapped resin check for
models without Hollow (it needs the Hollow cavity grid; later if wanted).

## Decisions

### D1. Data
`DrainHole` gets `bool through = false` and `double offset = 0` (−10…10 mm). `depth` stays the Manual depth (kept when
switching modes, so switching back restores it). Projects without the keys open as Manual.

### D2. Resolving the Through depth: `resolveHoleDepth(hole, mesh, bvh, wall?)`, model coordinates
Sample the bottom disc: the center plus two rings of 8 points (radius r/2 and r). For every sample a ray starts on the
contact plane at that sample and runs inward along the axis.
- **Mesh surfaces:** the first hit where the ray leaves solid material (hit normal facing the ray direction), after
  the entry surface. That finds the inner wall of an STL cavity, or the far side when there is none.
- **Hollow cavity** (model with Hollow on): march inward in 0.1 mm steps; the first step where the sample is farther
  than the wall from the mesh surface (new BVH distance query, bounded by the wall) is inside the cavity.

The touch distance is the minimum over all samples of both, then depth = touch + offset, clamped to 0.5…30 mm. No
hit within 30 mm: depth 30 and a flag for the panel message. Cost: 17 rays plus ≤ 17 × 300 bounded distance queries,
well under 1 ms on the benchmark mesh; it runs on placement, drag, tilt, wall or scale change.

Resolved in mesh coordinates with the model's scale applied to distances (holes follow scaling, depths are mm), so
scaling changes the resolved depth without an edit.

### D3. Where it is resolved
A pure core function. The controller caches the resolved depth per (hole, model state key) for drawing, picking and
the preview; the slicer and the coarse trapped check resolve it again in their workers (they already have the
meshes; BVHs come from the shared cache). No resolved value is stored in the project, so a project always slices
the same as it shows.

### D4. Holes without Hollow
The slicer runs a holes-only pass for models with holes but Hollow off: the hole and channel cylinders clear their
pixels in that model's own layers, without the cavity grid. Models with Hollow keep the full pass.

### D5. UI
Drain holes section: a two-way "Manual / Through" switch, Depth (enabled for Manual), Offset (enabled for Through).
The selected hole shows its resolved depth ("Through: 2.4 mm"). Apply to selected writes mode, depth and offset.

## Risks / Trade-offs

- Thin features near the hole can make a sample ray exit early (e.g. a rib). The minimum over samples then gives a
  short hole; the preview shows it before placing, and Offset or Manual fixes it.
- Non-closed meshes give unreliable "leaving solid" tests; the result is clamped and visible in the preview.
