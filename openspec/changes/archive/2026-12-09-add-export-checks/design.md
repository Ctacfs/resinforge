# Design

## Context

Signals already exist: `volumeViolations` per model (scene), `findIslands` on a slice result (IslandController, run
in the Supports mode), `SliceResult::trapped` (closed cavities on every real slice), `SupportController`
invalid/steep counts. What is missing is one list in the Slice mode tied to the current result, and a last look
before export.

## Goals / Non-Goals

**Goals:** one list, counts that match the current result, one click to the fix, a confirmation before exporting a
file with problems, no extra waiting.

**Non-Goals:** automatic fixes; thin-wall analysis of the model (wall thickness of hollowed models is the user's
setting; a geometric thickness check is a separate, heavier feature, left for the analysis mode on the roadmap);
checks of printer-specific limits beyond the build volume.

## Decisions

1. **Checks are derived, not stored.** `SliceController::checks` (QVariantList of
   `{id, ok, count, text, mode}`) is rebuilt when the result, the scene's volume state or support counts change.
   Ids: `volume`, `islands`, `cavities`, `invalidSupports`, `steepSupports`. Order is by severity: a model cut by the
   volume and islands first.
2. **Islands in the slice job.** After rasterizing, the job runs `findIslands` with the View block's minimum size
   (under 0.5 s for 1,000 layers by the existing budget; the slice job's 1.5× budget with compensation is not
   affected because detection is measured separately). The result travels with the slice, so `IslandController`
   adopts it when it adopts the slice (and the Slice mode adopts the check's islands when it adopts the check's
   slice). Changing only the minimum size re-runs detection on the kept slice, as in the Supports mode.
   Alternative considered: only reuse the Supports mode's results — rejected, the Slice mode would show "unknown"
   whenever the user did not visit Supports.
3. **Volume check from the scene.** A model outside the build volume is sliced cut (the slicer clips to the screen
   and the height); the check counts models with any violation. It is current with the scene, not with the result,
   but a placement change outdates the result anyway.
4. **Navigation.** A click on a warning switches the mode (`volume` → Transform with the first such model selected;
   `islands` → Supports and `Islands.focus(0)`; `cavities` → Hollow with the first cavity framed; supports →
   Supports with the invalid or steep supports selected). Existing focus functions are reused.
5. **Confirmation.** `Export…` with any ⚠ opens a small dialog listing the warnings with "Export anyway" (then the
   save dialog) and "Cancel". Steep supports are informational: they show ⚠ in the list but do not trigger the
   confirmation (they print, only less reliably). No "don't ask again": it is one click and it guards a print.

## Risks / Trade-offs

- An island from anti-aliasing specks could nag → mitigated by the existing minimum size and threshold.
- Islands at layer 0 do not exist by definition; a model floating above an empty plate is reported by its first lit
  layer's islands, which is what the user needs to see.
