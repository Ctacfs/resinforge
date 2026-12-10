# Proposal

## Why

Long support stems bend and break during peeling; other slicers tie neighbouring stems together with cross braces.
The raft edge can only slope outward today, while a raft whose bottom is narrower than its top (an undercut) is easier
to get a scraper under. The support profile has grown to eight fields in one list and will grow further.

## What Changes

- **Cross bracing:** columns standing on the raft (or the plate) are tied to neighbouring columns of the same model by
  X braces when their trunks are long. New profile fields: brace diameter, maximum distance between trunks that get
  braced, maximum trunk length without a brace (longer trunks get braces at least this often), maximum braces per
  trunk. Braces are part of the support geometry: shown, sliced and exported; they skip spans that would cut the model.
- **Raft:** the chamfer (mm) can be negative: positive keeps today's outward slope (bottom wider), negative makes the
  bottom narrower than the top. "Raft thickness" is labelled "Raft height".
- **Profile sections:** the profile fields are grouped into collapsible sections Tip, Stem, Base and Bracing;
  the Raft and lift block becomes collapsible too. The expanded/collapsed state is remembered.
- A new pre-release `0.1.0-alpha.2` after this change.

## Capabilities

### Modified Capabilities

- `supports`: support profiles (new fields, sections), raft and lift (signed chamfer, height label), new cross
  bracing requirement.
- `project-files`: supports in projects store the brace fields; projects from before bracing open without braces.

## Impact

- `src/core/support.hpp/.cpp`: new `SupportParams` fields with groups in the field table, brace planning and
  geometry per model, signed chamfer in `buildRaft` and `SupportPlate::clamp`.
- `src/app/supportcontroller.*`: brace mesh per model rebuilt with the raft; fields with their section.
- `src/app/qml/SupportPanel.qml`: `PanelSection`s per group.
- `src/project`: missing brace fields in a project's supports mean no braces.
- Tests: core (pairing, link limit, spacing, model clearance, signed chamfer), GUI self-test of supports.
