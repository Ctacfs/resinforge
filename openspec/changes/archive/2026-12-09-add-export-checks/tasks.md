## 1. Core and controllers

- [x] 1.1 Islands in the slice job (View minimum size), carried with the result; re-detection on a minimum size change
- [x] 1.2 IslandController adopts the slice's islands; SliceController adopts the check's islands
- [x] 1.3 `SliceController::checks` (volume, islands, cavities, invalid and steep supports), dimmed while outdated
- [x] 1.4 Island benchmark: detection time within 0.5 s inside the slice job

## 2. UI

- [x] 2.1 Checks section in SlicePanel (✓/⚠, counts, dimmed state); closed cavities line moved into it
- [x] 2.2 Click on a warning: mode switch and pointing at the first problem
- [x] 2.3 Confirmation before exporting with warnings (steep supports excluded)

## 3. Tests and docs

- [x] 3.1 Self-test: clean slice all ✓; lifted sphere island ⚠ and click to Supports; model beyond the edge ⚠ and click
      to Transform; minimum size change without slicing; export confirmation (Cancel writes nothing, Export anyway
      writes); steep only exports without a dialog; islands shown at once in Supports
- [x] 3.2 README, CLAUDE.md
- [x] 3.3 Manual check by the user
