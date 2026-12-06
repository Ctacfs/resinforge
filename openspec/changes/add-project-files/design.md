# Design

## Context

See proposal.md and the delta specs. The scene (`core::Scene`) holds objects with a shared `Mesh`, a name and a
`Placement`; meshes come from STL files loaded by `SceneController` workers. Printer and resin profiles live in
`ProfileStore`s; the resin controller keeps pending (unsaved) edits per profile. There is no notion of where a
mesh came from, and nothing is persisted per scene.

## Goals / Non-Goals

Goals: one project format for linked, embedded and mixed projects; a scene that reopens identically; clear
warnings when models or profiles changed; crash recovery; no UI freezes.
Non-goals: 3MF, saving slice results, versioned history inside the project, cloud anything.

## Decisions

### D1. One ZIP container, `project.json` + `models/`
A `.rfproj` file is always a ZIP. Linked-only projects contain just `project.json` (a few KB, still readable
with any unzip tool). Embedded files are stored as `models/<sha256>.<ext>` so identical files dedupe naturally.
`project.json` is stored uncompressed-friendly (deflated, but small); model files deflated at a fast level (1),
since STL compresses ~2–3× and speed matters more than size.
Alternative considered: plain JSON for linked projects and a ZIP for bundles — two readers/writers, two
extensions, conversions between them; the single container is less code overall.

ZIP library: **miniz** (MIT, single C file, used by many projects), fetched with `FetchContent` (pinned by
SHA-256) and compiled into a small internal static target. Qt has no public ZIP API.
The format lives in a new library `src/project` (Qt Core only, like `src/settings`, which already owns the
profile JSON): `project/zip.hpp` wraps miniz (write entries to a QIODevice, read entries by name), so miniz stays
out of the rest of the code; SHA-256 comes from `QCryptographicHash`.

### D2. `project.json` layout
```json
{
  "format": "resinforge-project", "version": 1,
  "app": "ResinForge 0.x",
  "models": [
    { "source": "m1", "name": "leaf_mug.stl", "unit": "mm",
      "base": [16 numbers], "rotation": [x,y,z], "scale": [x,y,z], "position": [x,y,z] } ],
  "sources": {
    "m1": { "kind": "linked", "relative": "models/leaf_mug.stl", "absolute": "/home/…/leaf_mug.stl",
            "sha256": "…", "size": 123456, "bounds": [minx,miny,minz,maxx,maxy,maxz] },
    "m2": { "kind": "embedded", "entry": "models/3f9a….stl", "sha256": "…", "size": 999 } },
  "printer": { "id": "…", "name": "…", "checksum": "…", "values": { … printer JSON … } },
  "resin":   { "id": "…", "name": "…", "checksum": "…", "values": { … effective resin JSON … } },
  "camera":  { "target": [..], "pivot": [..], "yaw": 0, "pitch": 0, "distance": 0 }
}
```
Sources are separate from models because duplicates share a mesh (and a file). Unknown keys are ignored on
read; `version` bumps only for incompatible changes. Supports and hollowing will add their own top-level keys.

### D3. Mesh sources
A new `core::ModelSource` (path, sha256, size, extension, embedded bytes when embedded) is attached to each
object (`SceneObject` gains a `std::shared_ptr<const ModelSource>` shared by duplicates, like the mesh). The
loader worker reads the file once, hashes the bytes (`QCryptographicHash`) and parses them; a 2 M-triangle
file still loads in ~130 ms.
Embedded models keep their original bytes in memory (they are needed to save again and there is no file to
re-read). For a linked model, Save As Bundle re-reads the file and checks the hash; if the file is gone or
changed, the mesh is written as binary STL instead and the user is told which models were re-serialized.
A missing linked model is kept **outside** the scene, in `SceneController` (name, placement, source record):
listed after the scene objects with ⚠ and "Locate file…", saved back unchanged, and never seen by rendering,
picking, slicing or Arrange — no code path has to handle a mesh-less object. Locating loads the file and adds
it with the stored placement (duplicates of the same file are resolved together).

### D4. Profile checksums
The checksum is SHA-256 over a canonical JSON (sorted keys, fixed number formatting) of the **print-relevant**
fields only: for a printer the screen, build height, mirroring, orientation and format; for a resin every
exposure/motion/layer field. Name, notes, vendor and "best for" are excluded, so renaming a profile or editing
its notes does not trigger warnings. On open:
- local profile with the id exists and its checksum equals the stored one → select it; if the stored resin
  values differ from the stored profile values only by the project's unsaved edits, restore them as pending
  edits (the project stores the resin's stored checksum and the effective values separately);
- otherwise → a non-modal warning bar in the Slice panel and a dialog on open listing the differing fields
  (project value vs local value), with "Use project values" (resin: pending edits; printer: imported as a user
  profile "<name> (from <project>)" unless an identical one exists) or "Keep my profile".

### D5. Unsaved state
A project is "modified" when the current `SceneState` differs from the one at the last save/open (compared by
the history's snapshot identity, so undoing back to the saved state clears the marker), or the selected printer
id or the effective resin checksum differs. No separate dirty flag to forget to set.

### D6. Background I/O and atomic writes
Save takes a snapshot on the UI thread (cheap: shared meshes and sources, placements, profile values) and builds
and writes the ZIP in a worker. The app writes through `QSaveFile` (temp file + rename), so a failure leaves the
old file. Open reads `project.json` first, then loads the models in parallel with the existing loader; the scene
is replaced in one step when everything is loaded (one undo history reset). Progress and cancel as for slicing.

### D7. Crash recovery
Recovery copies go to `<app data dir>/recovery/` (Linux: `~/.local/share/ResinForge/recovery/`; dev option
`--recovery-dir <dir>`, always passed by GUI tests). A `QLockFile` marks a running session (a lock left by a dead process is stale and taken over; a second
running instance does not write recovery copies). A recovery copy present at start means the previous
session did not exit normally (a normal exit deletes it) and triggers the restore offer. Recovery copies are ordinary
`.rfproj` files that embed only models without a source file (linked models stay linked), plus the original
project path, so restoring keeps "Save" pointing at the original file. Written by the same background writer
only when there are changes since the last recovery copy.

### D8. Opening files
Open/drag-and-drop route by extension: `.rfproj` opens a project (unsaved-changes prompt first; several
projects at once → only the first is opened, with a note), everything else is added as a model. Recent projects
(10) are kept in the settings file.

## Risks / Trade-offs

- Hashing adds work to model loading → done while reading, measured against the load budget in the benchmark.
- Keeping embedded bytes in memory doubles memory for embedded models → acceptable (STL bytes ≈ mesh size);
  linked models (the default) cost nothing extra.
- Placeholders complicate code paths that assume a mesh → covered by the self-test (open with a missing file,
  slice, arrange, save).
- A profile checksum algorithm change would flag every project → the algorithm is versioned in `project.json`.
