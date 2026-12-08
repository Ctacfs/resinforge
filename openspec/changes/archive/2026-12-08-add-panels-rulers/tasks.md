## 1. Collapsible panels

- [x] 1.0 Swap sides: mode panel left, common panel right; view cube and layer range slider on the right edge
- [x] 1.1 Settings `ui/leftCollapsed`, `ui/rightCollapsed` (`SettingsStore`, `Preferences`); tests
- [x] 1.2 `SidePanelTab.qml` and the layout in `Main.qml`: tab instead of the panel, animated width, collapse buttons, Ctrl+[ / Ctrl+]
- [x] 1.3 Mode panel name on the left tab; mode switches keep the state; panel shortcuts keep working

## 2. Rulers

- [x] 2.1 `LayerPreviewItem`: plate size in mm of the shown result
- [x] 2.2 `LayerRulers.qml`: top and left rulers, tick steps by zoom, cursor marks, X/Y readout from the front-left corner

## 3. Tests and docs

- [x] 3.1 Self-test: collapse/expand by key and click, viewport width, no vertex upload, persistence; ruler scale (a known feature's position in mm), tick step changes with zoom
- [x] 3.2 README, CLAUDE.md
- [x] 3.3 Manual check by the user
