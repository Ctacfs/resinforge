# Design: rename to ResinTinker

## Naming table

| What | ResinForge | ResinTinker |
|---|---|---|
| Display name, org/app name (QSettings, data folders) | `ResinForge` | `ResinTinker` |
| App id (desktop, metainfo, MIME file, icons) | `io.github.ResinForge.ResinForge` | `io.github.deepfoundry.ResinTinker` |
| Executable, Arch package | `resinforge` | `resintinker` |
| Project extension / format | `.rfproj` / `resinforge-project` | `.rtproj` / `resintinker-project` |
| MIME type | `application/x-resinforge-project` | `application/x-resintinker-project` |
| INI extension prefix | `resinforge.` | `resintinker.` |
| C++ namespace, include dir | `resinforge`, `resinforge/…` | `resintinker`, `resintinker/…` |
| CMake options, macros | `RESINFORGE_*` | `RESINTINKER_*` |
| QML module URI | `ResinForge` | `ResinTinker` |
| Windows ProgID | `ResinForge.Project` | `ResinTinker.Project` |

## Decisions

1. **Mechanical rename first, compatibility second.** A script replaces the spellings above (and renames files and
   directories with `git mv`) across sources, tests, packaging, workflows, docs and current specs; archived changes
   and old release notes in the metainfo are excluded. Compatibility code is then added by hand where old names
   must still be read. Doing it in two commits keeps the review readable.
2. **Project files.** Opening accepts both extensions (case-insensitive) and both format names; writing uses the new
   format name. A project opened from `.rfproj` keeps that path on Save (we do not rename the user's files); Save As
   and new projects default to `.rtproj`. The recovery copy becomes `recovery.rtproj`; a leftover
   `recovery.rfproj` in a copied ResinForge recovery folder is still offered.
3. **Settings migration** runs in `main()` before anything reads settings, only without `--config` and
   `--profiles-dir`:
   - Settings: if the ResinTinker native settings (`QSettings(NativeFormat, UserScope, "ResinTinker",
     "ResinTinker")`, registry on Windows, `~/.config/ResinTinker/ResinTinker.conf` on Linux) have no keys and the
     ResinForge ones do, copy every key. The copy itself makes the new store non-empty, so it happens once.
   - Data: if the ResinTinker data folder (`AppDataLocation`) has no `profiles/` and ResinForge's has, copy
     `profiles/` and `recovery/` recursively. ResinForge's data folder is found by replacing the trailing
     `ResinTinker/ResinTinker` of the location with `ResinForge/ResinForge` (same rule as Qt's path building).
   - The preview/UVtools cache is not copied (rebuilt on demand).
   - The step is a small Qt-Core helper in `src/settings` (`legacy.h`: `migrateFromResinForge(paths)`), unit-tested
     on temporary folders and an INI settings pair.
4. **Recent lists** keep their paths: they are just settings keys and point to user files that did not move.
5. **INI import** accepts both prefixes; when both are present (hand-edited file), `resintinker.` wins.
6. **Linux desktop integration**: the metainfo gets `<replaces><id>io.github.ResinForge.ResinForge</id></replaces>`
   and `<provides><id>…</id></provides>` is not needed. The MIME file declares the new type with globs `*.rtproj`
   and `*.rfproj` (the old type is not declared any more, so file managers show the new one).
7. **Windows installer** keeps the `AppId` GUID (upgrades and uninstall depend on it). With Inno's default
   `UsePreviousAppDir=yes`, an upgrade installs into the existing `ResinForge` folder; new installs go to
   `ResinTinker`. Registry: `.rtproj` and `.rfproj` → `ResinTinker.Project`; the old `ResinForge.Project` key is
   deleted on install so the association does not point to a stale ProgID.
8. **Arch PKGBUILD**: `pkgname=resintinker`, `replaces=(resinforge)`, `conflicts=(resinforge)`.
9. **Repository move** (user's step): create the `deepfoundry` org, transfer `ResinForge/ResinForge` to it, rename to
   `ResinTinker`. The app id follows the GitHub pattern `io.github.<org>.<app>`, hence
   `io.github.deepfoundry.ResinTinker`. Keep the empty `ResinForge` org: transferred-repository redirects stay valid as long as the old path
   is not reused, and holding the org prevents anyone else from taking it. Links in the code (About, metainfo,
   README) point to `github.com/deepfoundry/ResinTinker`.
10. **Version**: the next tag is `v0.1.0-alpha.6`; its metainfo release entry says "Renamed from ResinForge".

## Risks

- A missed spelling: after the script, `git grep -i resinforge` must list only compatibility code, its tests,
  the metainfo history and archived changes.
- Settings copied into a store that a self-test uses: self-tests always pass `--config`/`--profiles-dir`, which
  skips the migration.
