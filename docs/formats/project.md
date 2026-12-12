# ResinTinker project files (`.rtproj`)

A ZIP archive (written with miniz, ZIP64 when needed) containing:

| Entry | Content |
|---|---|
| `project.json` | the project description (deflate level 6) |
| `models/<sha256>.<ext>` | embedded model files, byte for byte as the original file (deflate level 1); one entry per distinct file |

## `project.json`

```json
{
  "format": "resintinker-project",
  "version": 1,
  "checksumVersion": 1,
  "app": "ResinTinker 0.1.0",
  "sources": {
    "m1": { "kind": "linked", "relative": "../models/mug.stl", "absolute": "/home/me/models/mug.stl",
            "sha256": "…", "size": 1234, "extension": "stl" },
    "m2": { "kind": "embedded", "entry": "models/3f9a….stl", "sha256": "3f9a…", "size": 999, "extension": "stl" }
  },
  "models": [
    { "source": "m1", "name": "mug.stl", "unit": "mm",
      "base": [1,0,0, 0,1,0, 0,0,1], "rotation": [0,0,30], "scale": [1,1,1],
      "position": [12.5, -7], "elevation": 6, "keepOnPlate": false,
      "supports": { "nextId": 3, "changedAfterSupports": false, "items": [
        { "id": 1, "kind": "column", "a": { "p": [x,y,z], "n": [x,y,z] }, "params": { "contactDiameter": 0.35, … } },
        { "id": 2, "kind": "bridge", "a": { … }, "b": { … }, "params": { … } } ] } }
  ],
  "printer": { "id": "builtin:…", "name": "…", "checksum": "…", "values": { "…printer profile JSON…" } },
  "resin": { "id": "user:…", "name": "…", "checksum": "…", "storedChecksum": "…", "values": { "…effective resin JSON…" } },
  "supportPlate": { "raft": true, "raftMerged": true, "raftThickness": 1, "raftMargin": 2, "raftChamfer": 1, "lift": 5 },
  "camera": { "target": [x,y,z], "distance": 300, "orientation": [w,x,y,z], "pivot": [x,y,z] },
  "originalPath": "recovery copies only: the project file the session belongs to"
}
```

- `version` changes only for incompatible changes; newer versions are refused with a message, unknown keys are
  ignored (later features add their own top-level keys).
- Sources are separate from models because duplicates share a mesh and a file.
- Linked files are looked up relative to the project file's directory first, then by the absolute path; the
  SHA-256 detects files changed since saving.
- Model placement: see `core::Placement` (`base` is the row-major 3×3 matrix of applied transforms; mesh
  vertices are centered on load, so the placement applies to the centered mesh).
- Profile checksums: SHA-256 of compact JSON (sorted keys) of the print-relevant fields only — printer:
  resolution, screen size, build height, mirror X/Y, orientation, output format; resin: every numeric field.
  Names, notes, vendor, colour and "best for" are excluded. `resin.checksum` covers the effective values,
  `resin.storedChecksum` the stored profile without the project's unsaved edits.
- Supports: tip points and normals are in mesh coordinates (the centered mesh), so they follow the placement;
  each support keeps the profile values it was created with. `changedAfterSupports` marks a model tilted or scaled
  after its supports were placed. Projects without these keys open with default plate settings and no supports.
