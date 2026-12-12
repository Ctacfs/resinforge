# Tasks

## 1. Rename

- [x] 1.1 Script the mechanical rename (spellings from the design table; `git mv` of include directories, icons,
      packaging files); exclude archived changes and old metainfo release entries; build both presets.
- [x] 1.2 Check `git grep -i resinforge` lists only what decision 1 allows; fix leftovers (docs, workflows, CLAUDE.md,
      README, `openspec/config.yaml`).

## 2. Compatibility

- [x] 2.1 Project open accepts `.rfproj` and `resinforge-project`; Save keeps an `.rfproj` path; Save As and new
      projects use `.rtproj`; recovery offers a copied `recovery.rfproj`; file filters list both; tests.
- [x] 2.2 INI import reads `resinforge.` and `resintinker.` lines (new wins); tests for printers and resins.
- [x] 2.3 `migrateFromResinForge` (settings keys, profiles, recovery; once; skipped with `--config`/`--profiles-dir`);
      unit tests; called from `main()`.
- [x] 2.4 Packaging: metainfo `<replaces>`, MIME globs for both extensions, Windows
      associations, removal of the old ProgID and executable, PKGBUILD `replaces`/`conflicts`; release workflow
      dry run (the alpha.6 release entry comes with the version bump).

## 3. Verify

- [x] 3.1 Both full suites; GUI self-tests pass under the new names.
- [x] 3.2 Manual check: first start with the user's ResinForge settings and profiles (copied, ResinForge untouched),
      open `leaf.rfproj`, save, Save As suggests `.rtproj`.
- [x] 3.3 User: create the `DeepFoundry` organization and transfer/rename the repository after the merge.
