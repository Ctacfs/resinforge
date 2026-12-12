#pragma once

#include <QString>
#include <QUrl>

class QQuickWindow;
class ViewportItem;
class TransformController;
class ProjectController;
class HomeController;

// --self-test-transform: scripted transforms on the loaded model; checks placement values, undo/redo,
// the build volume check, zoom-to-cursor on the transformed model, that frames are produced and
// that no vertex data is re-uploaded. Saves a screenshot (model out of volume) and exits 0/1.
void runTransformSelfTest(QQuickWindow* window, ViewportItem* viewport, TransformController* transform,
                          const QString& screenshot);

class SceneController;

// --self-test-scene: needs one model on the command line. Adds a second copy of the file, checks
// placement without overlap, click selection in the viewport, per-model transforms, duplicate (time,
// no upload), delete/clear + undo and arrange; saves a screenshot and exits 0/1.
void runSceneSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                      TransformController* transform, const QUrl& file, const QString& screenshot);

// --self-test-gizmo: scripted gizmo drags on the loaded model (move along X with a pause, cancel with Esc,
// rotate around Z, uniform scale, body drag); checks values, one undo step per drag and no vertex upload;
// saves a screenshot with the move gizmo shown and exits 0/1.
void runGizmoSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                      TransformController* transform, const QString& screenshot);

class PrinterController;

// --self-test-printers: needs one model and an isolated --profiles-dir. Creates a small printer, switches to
// it (timing, plate/volume update, no vertex upload), checks the remembered choice, manager validation and
// revert, PrusaSlicer export/import round trip and deleting the current profile; saves a screenshot of the
// manager and exits 0/1.
void runPrinterSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                        PrinterController* printers, const QString& screenshot);

class ResinController;

// --self-test-resins: Slice mode without models (use with an isolated --profiles-dir): on-the-fly edit
// without saving, invalid edit refused, Save as, best-for ordering and re-sorting on printer change,
// not-tuned hint, pending edits kept per profile and persisted, PrusaSlicer import, delete current;
// screenshot of the Slice panel; exit 0/1.
void runResinSelfTest(QQuickWindow* window, PrinterController* printers, ResinController* resins,
                      const QString& screenshot);

class SliceController;
class SceneController;
class TransformController;

// --self-test-slice: slices the loaded model (a sphere from genmesh), checks layer count and a layer's lit
// area against the analytic value, the layer preview, statistics on resin edits, outdated after a move and
// cancellation; screenshot of the layer preview; exit 0/1.
void runSliceSelfTest(QQuickWindow* window, SceneController* scene, TransformController* transform,
                      ResinController* resins, SliceController* slicing, const QString& screenshot);

class ProjectController;

// --self-test-project: needs one model on the command line (in a scratch directory) plus isolated
// --profiles-dir and --recovery-dir. Save/reopen round trip (placement, resin edits, modified marker, undo
// back to the saved state), bundle, missing and changed linked files, resin checksum warning and "use
// project values", then writes a recovery copy and exits without cleanup (simulated crash, exit code 0/1).
// --self-test-recovery: the next start; checks the restore offer and restores it; exit 0/1.
void runProjectSelfTest(QQuickWindow* window, SceneController* scene, ResinController* resins,
                        ProjectController* project, const QString& screenshot);
void runRecoverySelfTest(QQuickWindow* window, SceneController* scene, ProjectController* project,
                         const QString& screenshot);

class SupportController;
class SliceController;

// --self-test-supports: needs one model (asymmetric sphere) and isolated --profiles-dir/--recovery-dir.
// Supports mode: a real click is routed to the support tools (no model selection), columns by rays from below
// (first lifts the model), click on a support selects it, "model only" places through it, a bridge,
// Ctrl+click selection, Delete + undo, tilt marks the model, slicing shows the raft and stems, project round
// trip, timings; exit 0/1.
void runSupportSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                        SupportController* supports, ResinController* resins, SliceController* slicing,
                        ProjectController* project, const QString& screenshot);

// --self-test-support-editing: needs one model (asymmetric sphere) and isolated --config/--profiles-dir/
// --recovery-dir. Automatic island check (debounce, sphere bottom island, supported, focus, min size, off),
// Apply to selected + undo, tip drag (one undo step, stem press, cancel), G move with Enter/Esc through the
// real shortcuts, overhang switch and angle without vertex upload; exit 0/1.
void runSupportEditingSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                               SupportController* supports, ResinController* resins,
                               const QString& screenshot);

// --self-test-tree-supports: needs one model (asymmetric sphere) and isolated --config/--profiles-dir/
// --recovery-dir. Active support, E (too far, bridge, angles, undo per branch), contact drag keeps the trunk,
// trunk drag keeps the contacts, steep warning, Free edit node drag with clamp, branch removal, G moves a
// tree, slicing includes branches; exit 0/1.
void runTreeSupportsSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                             SupportController* supports, const QString& screenshot);

// --self-test-viewport-tools: needs one model (asymmetric sphere) and isolated --config/--profiles-dir/
// --recovery-dir. Layer range clip (cap pixel from the top, picking through the cut part, markers, no upload),
// section under the cursor (area, timing, switch), view cube (face and edge clicks, orbit center kept), clip
// reset on a new file; exit 0/1.
void runViewportToolsSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                              SupportController* supports, const QString& model, const QString& screenshot);

// --self-test-home: started without a model and with isolated --config/--profiles-dir/--recovery-dir; sphere.stl and
// handle.stl next to the screenshot. Home on start, Open leaves it and records models, previews and details, project
// preview and summary, Back to the plate without upload, hover details, model card click, missing file, cache; exit 0/1.
void runHomeSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene, ProjectController* project,
                     HomeController* home, const QString& screenshot);

// --self-test-panels: needs one model (asymmetric sphere) and isolated --config/--profiles-dir/--recovery-dir.
// Side panels collapse/expand by key and tab click (viewport width, no vertex upload, mode shortcuts still work,
// persistence); layer preview rulers (scale from the sliced plate, cursor readout in mm, tick step by zoom); exit 0/1.
void runPanelsSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                       SliceController* slicing, ResinController* resins, const QString& screenshot);

// --self-test-auto-slice: needs one model (sphere) and isolated --config/--profiles-dir/--recovery-dir. Slicing on
// entering the Slice mode, re-slice only after a committed field (not while typing), debounce, cancel holds,
// Export disabled while slicing, result shared with the island check both ways; exit 0/1.
void runAutoSliceSelfTest(QQuickWindow* window, SceneController* scene, ResinController* resins,
                          SliceController* slicing, const QString& screenshot);

// --self-test-export-checks: needs one model (sphere) and isolated --config/--profiles-dir/--recovery-dir. Checks
// section: clean slice all ✓, lifted model's island ⚠ and click to Supports (framed, islands shown at once), minimum
// island size change without slicing, model beyond the edge ⚠ and click to Transform, export confirmation; exit 0/1.
void runExportChecksSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                             SliceController* slicing, const QString& screenshot);

// --self-test-view: needs one model (asymmetric sphere) and isolated --config/--profiles-dir/--recovery-dir.
// View block: hide / fade each category (pixel checks), buttons in the panel, persistence, clicks through
// hidden supports, hidden models not clickable, slicing unaffected, no vertex upload on toggles; exit 0/1.
// --self-test-hollow: needs one model (sphere on the plate) and isolated --config/--profiles-dir/--recovery-dir.
// Hollow on + undo, trapped resin check (closed, hole opens it), hole click/X/undo, drag (one undo step),
// holes follow a rotation, bottom hole + channel on a model on the plate, ring in a sliced layer, project round
// trip; exit 0/1.
void runHollowSelfTest(QQuickWindow* window, SceneController* scene, ResinController* resins,
                       SliceController* slicing, ProjectController* project, const QString& screenshot);

void runViewSelfTest(QQuickWindow* window, ViewportItem* viewport, SceneController* scene,
                     SupportController* supports, ResinController* resins, SliceController* slicing,
                     const QString& screenshot);
