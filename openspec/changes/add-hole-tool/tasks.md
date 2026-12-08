## 1. Application

- [x] 1.1 `HollowController`: `adding` property, `setAdding`/`toggleAdding`, reset on leaving the mode; `click()` Select/Add branches; Esc order
- [x] 1.2 `qml/HollowPanel.qml`: Add hole toggle button with tooltip "(H)", H shortcut, hint text per tool
- [ ] 1.3 Previews: hover rays from the viewport, preview item for the hole (Add hole) and the channel (E); click matches the preview
- [ ] 1.4 Channels start at the hole's mouth (`holeCylinders`); core test
- [ ] 1.5 X deletes the selected models when no hole/support X applies

## 2. Tests and docs

- [x] 2.1 GUI self-test `--self-test-hollow`: Select click on the model selects it without a hole, empty click clears, Add hole places (sticky), H/Esc leave it, mode switch resets it; existing steps use Add hole
- [ ] 2.2 README, CLAUDE.md (tools done; previews, channel start, X)
- [ ] 2.3 Self-tests: hole and channel preview (geometry under a hover ray, matches the click), X deletes a model in Transform and not while a hole is selected
- [ ] 2.4 Manual check by the user
