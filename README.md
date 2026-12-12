# ResinTinker

[![CI](https://github.com/DeepFoundry/ResinTinker/actions/workflows/ci.yml/badge.svg)](https://github.com/DeepFoundry/ResinTinker/actions/workflows/ci.yml)

A fast, no-nonsense, open-source slicer for MSLA resin 3D printers.

Formerly **ResinForge** (up to 0.1.0-alpha.5): its settings, profiles and `.rfproj` projects are taken over on the
first start.

> Status: early development. Not usable yet.

## Goals

- **Fast and responsive.** The interface never freezes; slicing and hollowing run in the background.
- **No bloat.** No ads, no accounts, no cloud lock-in. Works fully offline.
  Any future online features (e.g. a resin database) are opt-in and off by default.
- **3D mouse support** (3Dconnexion SpaceMouse) out of the box.
- **Hollowing with drain holes and infill**, manual supports, anti-aliased slicing.
- **Home screen** with previews of recent projects and models (details on hover).
- **Cross-platform:** Linux (native Wayland), Windows, macOS.
- Works alongside [UVtools](https://github.com/sn4k3/UVtools): "Open in UVtools" in the Slice panel writes the
  sliced file and opens it there (UVtools is found on the `PATH`, as an AppImage in `~/Applications`, `~/.local/bin`
  or `/opt`, or in the Windows install folder; the location can be set in Preferences → External tools).

Built-in printers: the Anycubic Photon family (Photon Mono 4K, tested on the printer, plus 18 experimental ones from
the Photon Mono and Mono SE to the M5s Pro — their files are checked against UVtools, not yet printed) and the Elegoo
Mars 2 Pro (CTB, experimental). Other printers can be described as your own profiles (or imported from PrusaSlicer);
more output formats will follow.

## Download

Pre-release builds are on the [Releases](https://github.com/DeepFoundry/ResinTinker/releases) page:

- **Linux (x86_64):** `ResinTinker-<version>-x86_64.AppImage` — make it executable (`chmod +x`) and run it. Needs
  glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36 or newer, current Arch); runs natively on Wayland and on
  X11. For the SpaceMouse, `spacenavd` must be running. Arch users can build `packaging/arch/PKGBUILD`.
- **Windows 10/11 (x64):** the `-setup.exe` installer (per user, no administrator rights needed; `.rtproj` files open
  in ResinTinker) or the portable ZIP. The files are not signed yet, so SmartScreen asks once (*More info → Run
  anyway*).
- `SHA256SUMS` lists the checksums of the files.

## Building

Requirements: CMake ≥ 3.24, Ninja, a C++20 compiler, Qt ≥ 6.10 (with Qt Quick, Qt Shader Tools and,
on Linux, Qt Wayland). Optional: libspnav + spacenavd for SpaceMouse support on Linux.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
build/release/src/app/resintinker path/to/model.stl
```

On Arch Linux: `pacman -S cmake ninja qt6-base qt6-declarative qt6-shadertools qt6-wayland gtest libspnav spacenavd`.

## Controls

| Action | Mouse | SpaceMouse |
|---|---|---|
| Orbit | left drag | tilt / twist the cap |
| Pan | middle or right drag (or Shift + left) | slide the cap |
| Zoom | wheel (towards the cursor) | push / pull the cap |
| Set the orbit center | double-click the model surface; right double-click: center of the selection (plate center without one) | |
| Fit to view | `F` | button 1 |
| Reset view | `Home` | button 2 |
| Performance overlay | `F12` | FPS, frame and GPU time, last load and slice, memory, CPU load |
| Preferences | `Ctrl+,` | |
| Free move / rotate / scale gizmo | `G` / `R` / `S` (Esc: off), or *Free* in the section header | |
| Select a model | click it (Ctrl+click: add/remove) | |
| Select all / clear selection | `Ctrl+A` / `Esc` | |
| Delete / duplicate selected | `Delete` (also `X` in Transform) / `Ctrl+D` | in Supports/Hollow, Delete removes supports/holes only |
| Undo / redo | `Ctrl+Z` / `Ctrl+Shift+Z` (`Ctrl+Y` on Windows) | |

Mouse and SpaceMouse rotate around the orbit center and zoom towards it; a yellow dot marks it while the
view moves. Navigation is configurable in *Edit → Preferences…*: double-click orbit center, the marker and
the close-range speed floor (*Navigation*), SpaceMouse mode (object / camera), roll,
per-axis inversion, speeds and dead zone (with a live view of the device input), and for the mouse
the orbit button, wheel direction, zoom to cursor and orbit speed. The defaults are shown above.

## Models on the plate

Open (several files at once) and drag & drop **add** models to the plate; each new model is placed at a
free spot. The common panel on the right lists all models (⚠ marks a model outside the build volume) and is the same in
every mode; click a row or the model in the viewport to select it, Ctrl/Shift+click for several.
*Arrange* (Transform mode, Move section) lays out all models in rows; the spacing field next to it is the same
value as in *Preferences → Models* (5 mm by default);
*Clear plate* removes everything. Adding, deleting, duplicating, arranging and transforming share one
undo history.

## Transform mode

The mode bar at the top switches between *Transform*, *Hollow*, *Supports* and *Slice* (Ctrl+1 … Ctrl+4; Cmd on macOS). In Transform mode the mode panel on the left moves, rotates and scales the selected model (with
none or several selected it shows a hint):

- **Move**: X/Y are the model's footprint center relative to the plate center, Z its lowest point
  above the plate. *Keep on plate* (on by default) keeps it resting on the plate.
- **Rotate**: angles relative to the starting point; the −/+ buttons turn the model around the plate
  axes by the step (90° by default).
- **Scale**: percent or millimeters per axis, proportional by default; the model unit (mm / cm / inch)
  for files exported in other units. Tiny models trigger a "looks like inches" hint.
- **Apply** makes the current rotation and scale the new starting point (0°, 100%); **Reset** returns to it.
- A model leaving the build volume turns red and the panel names the exceeded directions.

Fields accept `.` or `,`, commit on Enter or focus loss, and step with the arrow keys, the mouse wheel
or the ▲/▼ arrows inside the field (Shift: ×10; holding an arrow repeats). Transforms never modify the mesh data, so they are instant even on multi-million-triangle models.

**Free transform:** the *Free* button in the Move, Rotate and Scale headers (or `G` / `R` / `S`) shows a
gizmo on the selected model. Drag the arrows or plane squares (or the model itself) to move, the rings
to rotate (the outer ring turns around the view direction), the cubes or the center to scale. Hold Ctrl
to snap (1 mm, the rotation step, 5 %); Esc or the right button cancels a drag; each drag is one undo step.

## Slice mode: slicing and layer preview

The Slice mode slices automatically: when you open it without a current result, and after a change of the models,
printer, layer height or anti-aliasing once the value is committed (Enter or leaving the field), in the background with
progress and *Cancel*. After a cancel it waits ("Not sliced", with a *Slice* button) until the next change. The
Supports mode's island check and the Slice mode share the result when the settings match, so switching between them
does not slice twice. Each layer is rasterized at the printer's
resolution with the resin's anti-aliasing (nonzero winding, so overlapping models and nested shells fill
correctly). The panel then shows the estimated print time, layer count and height, resin volume and the
largest layer. Exposure and motion changes only update the statistics. *Size compensation* in the resin offsets
every layer's outline: *XY compensation* grows (positive) or shrinks (negative) the solid, so holes change the other
way, and *Elephant foot* shrinks the bottom layers in addition; drain holes keep their size. *Layers* switches the view to a 2D
preview of one layer: the layer slider on the right edge of the view (or ↑/↓, PgUp/PgDn, mouse wheel on the
slider), wheel zoom towards the cursor, drag to pan, double-click to fit. The slider's label and the info line show
when the layer is finished ("after 1 h 12 min of 2 h 43 min", from the print time model, updated on resin edits).

*Checks* above the export list what can spoil the print, each with ✓ or ⚠ and a count: models outside the build
volume (parts outside are cut), unsupported islands (found on every slice, with the minimum size from the View block),
closed cavities, invalid supports (not sliced) and steep supports. A click on a warning switches to the mode where it
is fixed and points at the first problem. Exporting with warnings (steep supports aside) asks for confirmation first.

*Export…* writes the sliced result in the printer's format in the background: the Anycubic binary files (`.pwma`,
`.pwmb`, `.pm3n`, `.pm5s`, … — 18 extensions, file versions 515–518); the panel shows what is written, for example
"pm5s v518" (marked *experimental* for printers not yet tested). The file layout follows UVtools' implementation
and opens in UVtools. Layers keep 16 grey levels (the format's limit); the printer profile's mirroring is applied
(the built-in Anycubic profiles mirror X, like PrusaSlicer's). **CTB** (`.ctb`, file versions 2–4, default 3 as
ChiTuBox 1.6–1.8 writes; experimental) is written for printers with a ChiTu board, with 128 grey levels and without
encryption. CTB 2 and 3 cannot store a second lift/retract stage, a separate bottom retract speed or transition
layers: those fields are greyed out ("CTB v3 files cannot store this") and the estimate follows; choose file version 4
in the printer profile if the printer's firmware reads it. Encrypted CTB (ChiTuBox 1.9+) is not supported.

In the layer preview, rulers along the top and left edges show mm from the plate's front-left corner (X to the right,
Y up); they follow zoom and pan, and the cursor's X and Y are shown where they meet.

## Slice mode: resins

The *Slice* mode's panel holds the resin profile: layer height, anti-aliasing, transition layers,
bottom and normal layers (count, exposure, light-off delay, lift height and speed) and retract speed.
Resins tuned for the current printer (*Best for*) come first in the list; a hint appears when the chosen
resin is not tuned for the printer. **Changes apply at once without touching the profile**: changed fields
get a marker (click it to reset the field) and the profile shows "modified"; *Save*, *Save as…* or *Reset*
resolve them, and unsaved changes survive a restart. The built-in "Generic Standard Resin @ Mono 4K 0.05"
is a conservative starting point — calibrate for your resin. The *⋯* menu deletes a profile and imports /
exports PrusaSlicer SLA materials (including the lift/speed values PrusaSlicer's Anycubic profiles keep in
their notes). Your resins are JSON files next to the printer profiles (`profiles/resins/`).

## Printers

The printer is chosen in the drop-down list at the top right and applies at once: the plate, the build volume
check and Arrange use its size. *Manage printers…* (the last entry) opens the profile manager: built-in
profiles are read-only, *Duplicate* makes your own copy to edit (screen resolution and size — the pixel size
is shown —, build height, mirroring, orientation, output format, unsupported resin options), *Save* writes it.
Resin options the printer cannot use are listed in its profile, each with what the printer uses instead; the Slice
panel shows them disabled with a tooltip and the print time counts the replacement (the built-in Mono 4K has one
light-off delay for all layers, and comes back the way it went up, so "Retract height 2" follows the first lift
height). Lifts have two stages per group (bottom/normal): lift height and speed (slow), then Lift height 2 and speed 2
(fast; 0 = one stage); coming back, the rest of the lift at the retract speed, then Retract height 2 at Retract speed 2. Your profiles are JSON
files in `~/.local/share/ResinTinker/profiles/printers/` (macOS: `~/Library/Application Support/ResinTinker/…`,
Windows: `%APPDATA%\ResinTinker\…`).

**PrusaSlicer:** *Import PrusaSlicer…* reads an exported configuration (`.ini`) or a configuration bundle with
SLA printers (for example PrusaSlicer's own `AnycubicSLA.ini`) and tells you which values were missing;
*Export PrusaSlicer…* writes a profile PrusaSlicer can load as an SLA printer. UVtools' printer profiles name
their file format and version in the notes (`FILEFORMAT_PM3N`, `FILEVERSION_517`): the import takes both. Fields PrusaSlicer has no
place for travel as `; resintinker.…` comment lines, so a round trip keeps everything.

## Side panels

The panel of the active mode is on the left, under the mode buttons; the common panel (View, Plates) is on the right.
Either collapses to a narrow tab (the ‹ / › button, a click on the tab, Ctrl+[ for the left one, Ctrl+] for the right
one); the 3D view takes the space, and the state is remembered. Shortcuts of a collapsed mode panel keep working.

## Common panel: View and Plates

The **View** block sets each kind of object — models, plate, raft, support stems, support tips, drain holes — to visible (●),
semi-transparent (◐) or hidden (○); one slider sets the opacity of semi-transparent objects. Hidden objects are not
clickable. While support stems or tips are semi-transparent or hidden, the Place tool clicks through supports onto the model (Edit and Ctrl+click still select semi-transparent supports). It is
display only: slicing and export do not change. Two Supports-mode aids live here too: **Overhangs** (tint downward
faces flatter than the angle, default 45°) and **Islands** (automatic island check, with the minimum island size in
pixels, default 2), plus **Trapped resin** for the Hollow mode and **Section under the cursor**. Fit, Reset view and the SpaceMouse status are here as well. The
**Plates** block lists the models of the plate and has "Clear plate". Both blocks collapse; everything is remembered
between runs.

## Viewport tools

- **Layer range slider** (right edge of the 3D view, every mode): two handles cut the view by height, in layers of the
  current resin's layer height; the cut shows in orange. The wheel over the slider moves the nearer handle by one
  layer, a double-click returns it to its end. View only: slicing and export do not change; clicks go through the cut
  part. A newly opened file starts without a cut.
- **Section under the cursor** (every mode, switch in the View block): the outline of the layer at the height of the
  point under the cursor, with its area, layer number and height. Hidden while dragging or navigating.
- **View cube** (top right): turns with the camera; click a face to look at that side, an edge or a corner for the view
  between them. The orbit center stays.

## Hollow mode

The Hollow panel edits the selected model (or the only one): the **Hollow** switch and the **wall thickness** (default
2 mm). Slicing then clears the inside of the model farther than the wall from its surface (measured in 3D, across
layers), so floors and ceilings keep the wall too; parts thinner than twice the wall stay solid. A click on a model
selects it; with **Add hole** on (button in the panel or **H**; it stays on until pressed again or Esc) a preview
follows the cursor and a click places a **drain hole** (diameter from the panel, default 3 mm) along the surface normal.
Its depth is **Manual** (the panel's depth, default wall + 1 mm) or **Through**: the hole reaches until any point of its
bottom touches the next surface inside the model (a cavity already in the STL, or the Hollow cavity), plus an
**Offset** (−10…+10 mm); it follows moves, tilts, wall and scale changes, the preview shows it, and the panel shows the
active hole's depth (nothing within 30 mm: 30 mm and a note). Holes are cut on every model, with or without Hollow;
click a hole to select it (Ctrl+click adds), drag a selected hole to slide it, drag the handle at the end of its tail
to tilt it about its contact point (up to 80° from the surface; *Reset direction* undoes that), **X** or Delete removes. The panel
shows the active hole's values, and changing one applies it to the selected holes at once (one undo step; the Offset
slider is one step per drag). For models printed directly on the plate, **E** adds a
**channel** from the active hole's mouth to another point of the surface (the plate closes a hole in the bottom face);
a preview runs from the hole toward the cursor, and a click adds it.
Holes are stored on the model, follow its transforms, and are drawn semi-transparent in every mode. With *Trapped
resin* on (View block), a background check lists **closed cavities** (no path to the outside) about a second after a
change; the Slice panel warns about them too. **Infill** (off by default) fills the cavity with vertical pillars and
45° cross braces (cell size 8 mm, strut diameter 1.2 mm by default; the panel shows the share of the cavity it fills),
so the cavity ceiling needs no supports inside; lattice pieces that would hang in the air are left out, so the infill
adds no islands. Everything is undoable and saved in projects. Supports, rafts and other models are never hollowed.

## Supports mode

Supports are placed by hand. Three tools, switched with **Tab** (like ChituBox): **Place** — click the model to add a
support (a ghost tip previews it; the new support becomes the selected, active one); **Edit** — click a support to
select it; **Free edit** — drag handles. In all of them, **Ctrl+click** toggles a support in the selection (the last
selected or placed support is **active**, drawn brighter, as in Blender) and **Delete** or **X** removes the selected
supports. Keys work the Blender way:

- **E** grows **branches** from the active support: each click on the model adds a tip joined by a branch to the
  trunk, at the highest point where the branch is no steeper than the profile's maximum angle (45°). Esc or the
  right button stops. One undo step per branch.
- **Drag by part** in Edit: drag a tip to move only that contact point (the trunk stays, the tip cone re-aims at it);
  drag the trunk to move only the trunk (the contact points stay).
- **G** moves whole supports — trunks, branches and tips — along the surface (click or Enter confirms, Esc or the
  right button cancels).
- **Free edit**: handles at the trunk top and the branch nodes of the selected supports slide up and down the
  trunk; click a branch tip to select the branch, X removes just that branch.

Tip cones and branches steeper than the maximum angle are drawn magenta and counted in the panel: they are still
printed. **Apply to selected** puts the current profile values on the selected supports. Each drag, move or apply is
one undo step. Kinds:

- **Column**: from the clicked point down to the raft (a straight vertical trunk, with branches if you add them);
  when the way down hits the model, it ends on the model (model-to-model) automatically.
- **Bridge (2 points)**: click two points on the model to join them (Esc cancels the first point).

*Model only* lets clicks pass through existing supports to the model behind them (adding supports among many).
The first support lifts the model (*Model lift*, default 5 mm) and the supports stand on a raft (outline of the
support bases + margin, or a separate pad under each support; height, and a chamfer in mm: positive makes the bottom
wider than the top, negative narrower — an undercut for a scraper), all in the Supports panel. **Cross braces** tie
long trunks standing on the raft to their nearest neighbours of the same model: X braces in equal bays no longer
than the maximum trunk length without a brace (taller when needed to keep the diagonals within the maximum brace
angle, 45° from vertical), between trunks up to the maximum distance apart, at most the set number per trunk (0
turns bracing off); braces that would pass through the model are left out. Support profiles
(Light / Medium / Heavy, tuned for miniatures; fields in collapsible Tip / Stem / Base / Bracing sections) can be
edited on the fly, saved as your own, and **exported / imported as JSON**; placed supports keep the values they were
made with (supports in projects saved before bracing existed have none). Moving a model or turning it about Z
keeps its supports; other rotations and scaling rebuild them from the same surface points and mark the model
(⟂⚠ in the model list, stored in the project). Invalid supports are red and not sliced. Supports are undoable,
sliced and exported with the models and saved in projects.

**Islands** — parts of a layer that start printing in the air — are found automatically about a second after each
change (a background slice of the models with their supports): red markers at the islands (hidden behind the model
like any object) and a list in the Supports
panel; click a row to fly to the island. Turn it off or change the minimum size in the View block.

## Projects

*File → Save* (Ctrl+S) stores the plate as a `.rtproj` project: models and their placement, the printer and
resin values in use (including unsaved resin edits) and the camera view. Models opened from files stay
**linked** (the project refers to the file, so several projects can use one model); right-click a model and
choose *Embed in project* to store it inside the project, or use *Save As Bundle…* for a self-contained copy
with every model embedded. Linked files are found next to the project first (move the folder as a whole),
then by their original path; a missing file keeps its place in the list (⚠, *Locate file…*), a changed one is
reported. If the printer or resin profile changed since the project was saved (or is not installed), you
choose between the project's values and your own. The title shows `•` while there are unsaved changes; after
an unexpected exit ResinTinker offers to restore the last recovery copy (*Preferences → Project*). Format:
`docs/formats/project.md`.

## Settings

Changes are previewed immediately; OK or Apply saves them (Cancel reverts) to the platform's standard location
(Linux: `~/.config/ResinTinker/ResinTinker.conf`, macOS: `~/Library/Preferences/`, Windows: the
registry under `HKEY_CURRENT_USER\Software\ResinTinker`). Use `--config <file>` to work with a separate
settings file instead. Invalid values fall back to defaults; settings never leave your machine.
The *Units* section chooses how lengths (millimeters or inches) and speeds (mm/s or mm/min) are shown and typed:
model, plate, support and hollowing lengths and the rulers follow it, while layer height, lift/retract heights,
compensations and the pixel size stay in millimeters, as in other resin slicers. Profiles, projects and exported
files always keep millimeters and mm/s.
The *Models* section sets the default unit for STL files (which carry none) and the spacing used by
Arrange and when placing new models.

## License

[AGPL-3.0-or-later](LICENSE).
