import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import ResinTinker

// Supports mode side panel: Place/Edit tools (Tab), column/bridge, "model only", the support profile (on-the-fly
// edits, save, export/import) and the plate-wide raft/lift settings.
Pane {
    id: root

    objectName: "supportPanel"
    padding: 8

    property string notice: ""
    property bool noticeIsError: false
    function showNotice(text, isError) {
        notice = text
        noticeIsError = isError
    }
    function report(r, okText) {
        if (r.ok)
            showNotice(okText, false)
        else
            showNotice(r.error, true)
    }
    function isModified(key) { return Supports.modifiedFields.indexOf(key) >= 0 }

    component ValueRow: RowLayout {
        id: vrow
        property string label
        property string unit: qsTr("mm")
        // "length": shown in the Preferences length unit (stored in mm); "" uses `unit` as is.
        property string unitKind: "length"
        property real value
        property real step: 0.1
        property int decimals: 2
        property bool marked: false
        property string error: ""
        signal committed(real v)
        Layout.fillWidth: true
        Rectangle {
            implicitWidth: 4
            Layout.fillHeight: true
            radius: 2
            color: palette.highlight
            opacity: vrow.marked ? 1 : 0
        }
        Label {
            text: vrow.label
            Layout.fillWidth: true
            elide: Text.ElideRight
            font.bold: vrow.marked
            ToolTip.visible: vrow.error !== "" && errHover.hovered
            ToolTip.text: vrow.error
            HoverHandler { id: errHover }
        }
        NumberField {
            objectName: "support_" + vrow.label
            Layout.preferredWidth: 90
            decimals: vrow.decimals
            step: vrow.step
            unitKind: vrow.unitKind
            value: vrow.value
            color: vrow.error !== "" ? "#ff8a80" : palette.text
            onCommitted: v => vrow.committed(v)
        }
        Label { text: vrow.unitKind === "length" ? Preferences.lengthLabel : vrow.unit; opacity: 0.7; Layout.preferredWidth: 26 }
    }

    Shortcut {
        sequence: "Tab"
        enabled: root.visible // only the current mode's panel is visible
        onActivated: Supports.toggleTool()
    }
    Shortcut {
        // Blender-style delete (Delete works too, via the Edit menu). Text fields keep typed letters.
        objectName: "deleteSupportsShortcut"
        sequence: "X"
        enabled: root.visible && Supports.selectedCount > 0
        onActivated: Supports.deleteSelected()
    }
    Shortcut {
        // Blender-style move of the selected supports along the model surface.
        sequence: "G"
        enabled: root.visible && Supports.selectedCount > 0 && !Supports.moving
        onActivated: Supports.startMove()
    }
    Shortcut {
        // Blender-style extrude: grow branches from the active (last selected) support.
        objectName: "growShortcut"
        sequence: "E"
        enabled: root.visible && !Supports.moving && !Supports.growing
        onActivated: Supports.startGrow()
    }
    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: root.visible && Supports.moving
        onActivated: Supports.confirmMove()
    }
    Shortcut {
        sequence: "Esc"
        enabled: root.visible && (Supports.bridgePending || Supports.selectedCount > 0 || Supports.moving ||
                                  Supports.growing)
        onActivated: Supports.cancel()
    }

    FileDialog {
        id: exportDialog
        title: qsTr("Export support profile")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("Support profiles (*.json)")]
        defaultSuffix: "json"
        onAccepted: root.report(Supports.exportProfile(selectedFile), qsTr("Profile exported"))
    }
    FileDialog {
        id: importDialog
        title: qsTr("Import support profiles")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Support profiles (*.json)"), qsTr("All files (*)")]
        onAccepted: {
            const r = Supports.importProfiles(selectedFiles)
            root.report(r, qsTr("Imported %n profile(s)", "", r.imported))
        }
    }
    Dialog {
        id: saveAsDialog
        title: qsTr("Save support profile as")
        anchors.centerIn: Overlay.overlay
        modal: true
        standardButtons: Dialog.Save | Dialog.Cancel
        width: 320
        TextField {
            id: saveAsName
            width: parent.width
            placeholderText: qsTr("Profile name")
        }
        onOpened: { saveAsName.text = ""; saveAsName.forceActiveFocus() }
        onAccepted: root.report(Supports.saveProfileAs(saveAsName.text), qsTr("Profile saved"))
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: parent.width
            spacing: 6

            // Tools.
            Label { text: qsTr("Tool"); font.bold: true }
            RowLayout {
                Layout.fillWidth: true
                ButtonGroup { id: toolGroup }
                Button {
                    objectName: "toolPlace"
                    text: qsTr("Place")
                    checkable: true
                    checked: Supports.tool === "place"
                    ButtonGroup.group: toolGroup
                    Layout.fillWidth: true
                    onClicked: Supports.tool = "place"
                }
                Button {
                    objectName: "toolEdit"
                    text: qsTr("Edit")
                    checkable: true
                    checked: Supports.tool === "edit"
                    ButtonGroup.group: toolGroup
                    Layout.fillWidth: true
                    onClicked: Supports.tool = "edit"
                }
                Button {
                    objectName: "toolFree"
                    text: qsTr("Free edit")
                    checkable: true
                    checked: Supports.tool === "free"
                    ButtonGroup.group: toolGroup
                    Layout.fillWidth: true
                    onClicked: Supports.tool = "free"
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                opacity: 0.7
                font.pointSize: 8.5
                text: Supports.growing
                      ? qsTr("E: click the model to add branches to the active support. Esc or right button stops.")
                      : Supports.tool === "place"
                      ? qsTr("Click the model to add a support (it becomes active). Ctrl+click selects supports, E grows branches from the active one, X or Delete removes, G moves. Tab: Edit.")
                      : Supports.tool === "edit"
                      ? qsTr("Click a support to select it, Ctrl+click to add to the selection (the last one is active). Drag a selected tip to move only the contact point, its trunk to move only the trunk; G moves whole supports, E grows branches, X or Delete removes. Tab: Free edit.")
                      : qsTr("Drag the handles of the selected supports up and down the trunk (trunk top and branch nodes). Click a branch tip to select the branch, X removes it. Tab: Place.")
            }
            RowLayout {
                visible: Supports.tool === "place"
                Layout.fillWidth: true
                ButtonGroup { id: kindGroup }
                RadioButton {
                    objectName: "kindColumn"
                    text: qsTr("Column")
                    checked: Supports.kind === "column"
                    ButtonGroup.group: kindGroup
                    onClicked: Supports.kind = "column"
                }
                RadioButton {
                    objectName: "kindBridge"
                    text: qsTr("Bridge (2 points)")
                    checked: Supports.kind === "bridge"
                    ButtonGroup.group: kindGroup
                    onClicked: Supports.kind = "bridge"
                }
            }
            CheckBox {
                objectName: "modelOnly"
                visible: Supports.tool === "place"
                text: qsTr("Model only (click through supports)")
                checked: Supports.modelOnly
                onToggled: Supports.modelOnly = checked
            }
            Label {
                Layout.fillWidth: true
                visible: Supports.preparing
                text: qsTr("Preparing the models…")
                opacity: 0.8
            }
            Label {
                objectName: "supportMessage"
                Layout.fillWidth: true
                visible: Supports.message !== ""
                wrapMode: Text.WordWrap
                color: Supports.bridgePending ? palette.text : "#ffb74d"
                text: Supports.message
            }

            // Status.
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("%n support(s)", "", Supports.supportCount) +
                          (Supports.selectedCount > 0 ? qsTr(", %n selected", "", Supports.selectedCount) : "")
                }
                Button {
                    objectName: "deleteSupports"
                    text: qsTr("Delete")
                    enabled: Supports.selectedCount > 0
                    onClicked: Supports.deleteSelected()
                }
            }
            Label {
                Layout.fillWidth: true
                visible: Supports.invalidCount > 0
                wrapMode: Text.WordWrap
                color: "#ff8a80"
                text: qsTr("%n invalid support(s) (red) are not sliced", "", Supports.invalidCount)
            }
            Label {
                objectName: "steepLabel"
                Layout.fillWidth: true
                visible: Supports.steepCount > 0
                wrapMode: Text.WordWrap
                color: "#e57ee0"
                text: qsTr("%n support(s) with steep parts (magenta): printed, but may fail", "", Supports.steepCount)
            }
            Label {
                Layout.fillWidth: true
                visible: Supports.changedModels > 0
                wrapMode: Text.WordWrap
                color: "#ffb74d"
                text: qsTr("%n model(s) were tilted or scaled after the supports were placed: check the supports",
                           "", Supports.changedModels)
            }
            Button {
                text: Scene.selectionCount > 0 ? qsTr("Remove supports of the selected models")
                                               : qsTr("Remove all supports")
                enabled: Supports.supportCount > 0
                Layout.fillWidth: true
                onClicked: Supports.clearSupports()
            }

            // Islands (automatic check, see the View block).
            MenuSeparator { Layout.fillWidth: true; visible: Islands.enabled }
            RowLayout {
                Layout.fillWidth: true
                visible: Islands.enabled
                // Text only, no BusyIndicator: a running animation throttles the viewport's SpaceMouse frames
                // on Wayland (see CLAUDE.md).
                Label {
                    objectName: "islandSummary"
                    Layout.fillWidth: true
                    font.bold: true
                    wrapMode: Text.WordWrap
                    color: Islands.checked && Islands.count > 0 ? "#ff8a80" : palette.windowText
                    text: Islands.stale ? qsTr("%n island(s), updating…", "", Islands.count)
                          : !Islands.checked ? qsTr("Islands: checking…")
                          : Islands.count === 0 ? qsTr("No islands")
                          : qsTr("%n island(s)", "", Islands.count)
                }
            }
            ListView {
                objectName: "islandList"
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(contentHeight, 160)
                visible: Islands.enabled && (Islands.checked || Islands.stale) && Islands.count > 0
                opacity: Islands.stale ? 0.5 : 1.0 // the last result while it is recomputed
                clip: true
                model: Islands.islands
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    padding: 2
                    text: Preferences.lengthUnit < 0 ? "" : qsTr("Layer %1 · %2 · %3").arg(modelData.layer)
                              .arg(Preferences.formatLength(modelData.z, 2)).arg(Preferences.formatArea(modelData.area, 2))
                    font.pointSize: 9
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("Show this island")
                    onClicked: Islands.focus(index)
                }
            }

            MenuSeparator { Layout.fillWidth: true }

            // Profile.
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Profile"); font.bold: true; Layout.fillWidth: true }
                ToolButton {
                    text: "⋯"
                    onClicked: profileMenu.open()
                    Menu {
                        id: profileMenu
                        MenuItem { text: qsTr("Save"); enabled: !Supports.currentBuiltin && Supports.modifiedFields.length > 0
                                   onTriggered: root.report(Supports.saveProfile(), qsTr("Profile saved")) }
                        MenuItem { text: qsTr("Save as…"); onTriggered: saveAsDialog.open() }
                        MenuItem { text: qsTr("Reset edits"); enabled: Supports.modifiedFields.length > 0
                                   onTriggered: Supports.resetEdits() }
                        MenuSeparator {}
                        MenuItem { text: qsTr("Export…"); onTriggered: exportDialog.open() }
                        MenuItem { text: qsTr("Import…"); onTriggered: importDialog.open() }
                        MenuSeparator {}
                        MenuItem { text: qsTr("Delete"); enabled: !Supports.currentBuiltin
                                   onTriggered: root.report(Supports.removeProfile(), qsTr("Profile deleted")) }
                    }
                }
            }
            ComboBox {
                objectName: "supportProfile"
                Layout.fillWidth: true
                model: Supports.profiles
                textRole: "name"
                valueRole: "id"
                currentIndex: Supports.profiles.findIndex(p => p.id === Supports.currentId)
                displayText: currentText + (Supports.modifiedFields.length > 0 ? qsTr(" (modified)") : "")
                onActivated: Supports.selectProfile(currentValue)
            }
            // Profile fields in collapsible sections, in the order of the field table.
            Repeater {
                model: [{ id: "tip", title: qsTr("Tip") }, { id: "stem", title: qsTr("Stem") },
                        { id: "base", title: qsTr("Base") }, { id: "bracing", title: qsTr("Bracing") }]
                PanelSection {
                    id: section
                    required property var modelData
                    objectName: "supportSection_" + modelData.id
                    Layout.fillWidth: true
                    title: modelData.title
                    expanded: !Preferences.supportSectionCollapsed(modelData.id)
                    onExpandedChanged: Preferences.setSupportSectionCollapsed(modelData.id, !expanded)
                    Repeater {
                        model: Supports.fields.filter(f => f.group === section.modelData.id)
                        ValueRow {
                            required property var modelData
                            readonly property bool angle: modelData.key === "maxBranchAngle" || modelData.key === "braceMaxAngle"
                            readonly property bool count: modelData.key === "braceMaxLinks"
                            label: modelData.label
                            value: Supports.values[modelData.key] === undefined ? 0 : Supports.values[modelData.key]
                            step: modelData.step
                            unit: angle ? "°" : count ? "" : qsTr("mm")
                            unitKind: angle || count ? "" : "length"
                            decimals: angle || count ? 0 : 2
                            marked: root.isModified(modelData.key)
                            error: Supports.fieldErrors[modelData.key] === undefined ? "" : Supports.fieldErrors[modelData.key]
                            onCommitted: v => Supports.setField(modelData.key, v)
                        }
                    }
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                opacity: 0.6
                font.pointSize: 8.5
                text: qsTr("Profile changes apply to new supports; placed supports keep their values.")
            }
            Button {
                objectName: "applyToSelected"
                Layout.fillWidth: true
                text: Supports.selectedCount > 0 ? qsTr("Apply to selected (%1)").arg(Supports.selectedCount)
                                                 : qsTr("Apply to selected")
                enabled: Supports.selectedCount > 0
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("Set these profile values on the selected supports")
                onClicked: Supports.applyToSelected()
            }

            MenuSeparator { Layout.fillWidth: true }

            // Plate.
            PanelSection {
            objectName: "supportSection_raft"
            Layout.fillWidth: true
            title: qsTr("Raft and lift")
            expanded: !Preferences.supportSectionCollapsed("raft")
            onExpandedChanged: Preferences.setSupportSectionCollapsed("raft", !expanded)
            CheckBox {
                objectName: "raftEnabled"
                text: qsTr("Raft")
                checked: Supports.raft
                onToggled: Supports.setRaft(checked)
            }
            CheckBox {
                objectName: "raftMerged"
                text: qsTr("Merged raft")
                enabled: Supports.raft
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("On: one raft around all supports of a model. Off: a separate pad under each support.")
                checked: Supports.raftMerged
                onToggled: Supports.setRaftMerged(checked)
            }
            ValueRow { label: qsTr("Raft height"); value: Supports.raftThickness; enabled: Supports.raft
                       onCommitted: v => Supports.setPlateValue("raftThickness", v) }
            ValueRow { label: qsTr("Raft margin"); value: Supports.raftMargin; enabled: Supports.raft
                       onCommitted: v => Supports.setPlateValue("raftMargin", v) }
            ValueRow { label: qsTr("Raft chamfer"); value: Supports.raftChamfer; enabled: Supports.raft
                       objectName: "raftChamferRow"
                       ToolTip.visible: chamferHover.hovered
                       ToolTip.delay: 500
                       ToolTip.text: qsTr("Positive: the raft bottom is wider than its top. Negative: narrower (an undercut for a scraper).")
                       HoverHandler { id: chamferHover }
                       onCommitted: v => Supports.setPlateValue("raftChamfer", v) }
            ValueRow { label: qsTr("Model lift"); value: Supports.lift
                       onCommitted: v => Supports.setPlateValue("lift", v) }
            }

            Label {
                objectName: "supportNotice"
                Layout.fillWidth: true
                visible: root.notice !== ""
                wrapMode: Text.WordWrap
                color: root.noticeIsError ? "#ff8a80" : palette.text
                text: root.notice
            }
        }
    }
}
