# Tasks

## 1. Rename

- [ ] 1.1 Script the mechanical rename (spellings from the design table; `git mv` of include directories, icons,
      packaging files); exclude archived changes and old metainfo release entries; build both presets.
- [ ] 1.2 Check `git grep -i resinforge` lists only what decision 1 allows; fix leftovers (docs, workflows, CLAUDE.md,
      README, `openspec/config.yaml`).

## 2. Compatibility

- [ ] 2.1 Project open accepts `.rfproj` and `resinforge-project`; Save keeps an `.rfproj` path; Save As and new
      projects use `.rtproj`; recovery offers a copied `recovery.rfproj`; file filters list both; tests.
- [ ] 2.2 INI import reads `resinforge.` and `resintinker.` lines (new wins); tests for printers and resins.
- [ ] 2.3 `migrateFromResinForge` (settings keys, profiles, recovery; once; skipped with `--config`/`--profiles-dir`);
      unit tests; called from `main()`.
- [ ] 2.4 Packaging: metainfo `<replaces>` and the alpha.6 release entry, MIME globs for both extensions, Windows
      associations and removal of the old ProgID, PKGBUILD `replaces`/`conflicts`; release workflow dry run.

## 3. Verify

- [ ] 3.1 Both full suites; GUI self-tests pass under the new names.
- [ ] 3.2 Manual check: first start with the user's ResinForge settings and profiles (copied, ResinForge untouched),
      open `leaf.rfproj`, save, Save As suggests `.rtproj`.
- [ ] 3.3 User: create the `deepfoundry` organization and transfer/rename the repository after the merge.
