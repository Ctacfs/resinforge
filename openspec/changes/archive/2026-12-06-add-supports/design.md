# Design

## Context

See proposal.md and the delta specs. Scene objects hold a shared mesh (vertices centered once), a `Placement`
and a `ModelSource`; the scene history stores immutable snapshots. The slicer takes world-space meshes; the
renderer draws scene objects with their world matrix; picking uses a GPU depth/id pass.

## Decisions

### D1. Data
`core::Support { id, kind (Column | ModelToModel | Bridge), a, b (Tip: point + normal, mesh coordinates),
SupportParams params }`. Model-to-model is decided when geometry is built (the way down is blocked), so the stored
kind of a placed plate support is Column; Bridge stores both ends. `SceneObject` gains
`std::shared_ptr<const SupportSet> supports` (vector + `changedAfterSupports` mark) so snapshots stay cheap.
`SceneState` gains `SupportPlate { raft, raftThickness, raftMargin, raftChamfer, lift }`.

### D2. Coordinates
Tips live in mesh coordinates, so supports follow the model. World tip = world transform × point; normal =
inverse-transpose × normal, normalized. A placement change whose linear part differs from the old one by more
than a rotation about Z (R = L_new·L_old⁻¹ must be orthonormal with R·ẑ = ẑ) sets `changedAfterSupports`.

### D3. Geometry (core, Qt-free)
`buildSupports(objects, plate, bvhs)` produces per model one mesh with its valid supports and raft, plus one
mesh with invalid supports (for red display). Column: contact disc (radius = contact/2) sunk `penetration` into
the model, cone along the outward normal to the tip end T = P + n·tipLength (if the normal points up, the tip
axis is bent towards −Z), joint sphere, vertical stem from T down to the raft top, base cone (base diameter,
base height). If the downward ray from T hits a model (any object, cast in each object's local space against
its BVH) → model-to-model: the stem ends at the hit point with a small inverted tip. Bridge: tip cones at both
ends, joint spheres, stem T_a–T_b. Invalid: T below raft top + base height, tip facing into the model
(n·(T−P) ≤ 0 after a transform), bridge with |T_a−T_b| < stem diameter. Primitives are closed, overlapping
meshes (12-sided stems, 8×6 spheres); the slicer's nonzero winding unions them. Raft: convex hull of the base
footprints of all valid plate-standing supports of a model, offset by the margin, extruded by the thickness with
the bottom offset by the chamfer (wider base, easier to pry off).

### D4. Picking without the GPU pass
In the Supports mode, rays come from the camera (unproject). Models: BVH ray cast in mesh space → exact point and
triangle normal (needed for the tip direction anyway). Supports: analytic ray–capsule tests against stems and
tips in world space (thousands of capsules: microseconds). "Model only" skips the support test.

### D5. BVH
Binned SAH over triangles (core, Qt-free), built in a worker on first use and cached per mesh (duplicates share
it). 2 M triangles: a few hundred ms in the background; until it is ready, placing shows "preparing…". Ray cast:
iterative traversal, nearest hit.

### D6. Rendering
Per model: one generated mesh for supports + raft (support colour), one for selected supports (highlight) and one
for invalid ones (red), drawn with identity transform through the existing mesh pipeline. Rebuilt on change
(1,000 supports ≈ 150 k triangles, a few ms); the model meshes are untouched (no re-upload). Instancing is a
possible later optimisation if large counts need it.

### D7. Lift and raft settings
Adding the first support to a model sets `keepOnPlate = false` and `elevation = raftThickness (if raft) + lift`
in the same history step. Changing lift or raft thickness re-applies this to every model with supports (one
step).

### D8. Profiles
`SupportProfileStore` (settings library, same generic store as printers/resins, directory `supports/`):
built-in Light/Medium/Heavy, user JSON files. On-the-fly edits are kept in memory for the session (new supports
use the effective values). Export writes the profile JSON envelope to a chosen file; import reads one or more
such files into user profiles.

### D9. Tools
`SupportController` (QML `Supports`) owns the tool state (Place/Edit, kind Column/Bridge, model only, pending
bridge point), the selection of supports and the profiles; the viewport forwards clicks/hover in the Supports
mode. Ctrl+click toggles selection in both tools; Tab switches tools.

### D10. Slicing, export, projects
`SliceController` adds the generated world-space meshes (identity transform) to the slice input; the outdated
fingerprint includes the support sets and the plate settings. `project.json`: per model `supports` array and
`supportsChanged`; root `supportPlate`. Unknown to older builds (ignored), no format version bump.

## Risks / Trade-offs

- Rebuilding a model's whole support mesh on each change is O(supports) → fine for thousands; incremental
  updates later if needed.
- Model-to-model detection casts against all models: O(models × log tris) per support, negligible.
- Tips on very thin features may produce bridges through the model; the user sees it in the preview and the
  layers.
