import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinForge

// Hollow mode side panel: the selected model's Hollow switch, wall and infill, drain hole values (the active
// hole's; changes apply to the selected holes at once), hints for placing holes and channels, and the closed cavity ("trapped resin") list.
Pane {
    id: root

    objectName: "hollowPanel"
    padding: 8

    component ValueRow: RowLayout {
        id: vrow
        property string label
        property string key
        property real value
        property real step: 0.1
        property int decimals: 1
        property bool fieldEnabled: true
        signal committed(real v)
        Layout.fillWidth: true
        Label { text: vrow.label; Layout.fillWidth: true; elide: Text.ElideRight }
        NumberField {
            objectName: "hollow_" + vrow.key
            enabled: vrow.fieldEnabled
            Layout.preferredWidth: 90
            decimals: vrow.decimals
            step: vrow.step
            unitKind: "length"
            value: vrow.value
            onCommitted: v => vrow.committed(v)
        }
        Label { text: Preferences.lengthLabel; opacity: 0.7; Layout.preferredWidth: 26 }
    }

    Shortcut {
        objectName: "deleteHolesShortcut"
        sequence: "X"
        enabled: root.visible && (Hollow.selectedCount > 0 || Hollow.channelSelected)
        onActivated: Hollow.deleteSelected()
    }
    Shortcut {
        objectName: "channelShortcut"
        sequence: "E"
        enabled: root.visible && !Hollow.growing
        onActivated: Hollow.startGrow()
    }
    Shortcut {
        objectName: "addHoleShortcut"
        sequence: "H"
        enabled: root.visible
        onActivated: Hollow.toggleAdding()
    }
    Shortcut {
        sequence: "Esc"
        enabled: root.visible && (Hollow.selectedCount > 0 || Hollow.growing || Hollow.adding)
        onActivated: Hollow.cancel()
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: parent.width
            spacing: 6

            Label { text: qsTr("Shell"); font.bold: true }
            Label {
                visible: !Hollow.hasTarget
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                opacity: 0.7
                text: qsTr("Select a single model")
            }
            ColumnLayout {
                visible: Hollow.hasTarget
                Layout.fillWidth: true
                spacing: 4
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    opacity: 0.7
                    text: Hollow.targetName
                }
                CheckBox {
                    objectName: "hollowEnabled"
                    text: qsTr("Hollow")
                    checked: Hollow.hollowEnabled
                    onToggled: Hollow.setHollowEnabled(checked)
                }
                ValueRow {
                    label: qsTr("Wall thickness")
                    key: "wall"
                    value: Hollow.wall
                    onCommitted: v => Hollow.setWall(v)
                }
            }

            ColumnLayout {
                objectName: "infillSection"
                visible: Hollow.hasTarget && Hollow.hollowEnabled
                Layout.fillWidth: true
                spacing: 4
                MenuSeparator { Layout.fillWidth: true }
                Label { text: qsTr("Infill"); font.bold: true }
                CheckBox {
                    objectName: "infillEnabled"
                    text: qsTr("Infill")
                    checked: Hollow.infillEnabled
                    onToggled: Hollow.setInfillEnabled(checked)
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("Pillars with 45° cross braces inside the cavity: they hold the ceiling without supports inside")
                }
                ColumnLayout {
                    enabled: Hollow.infillEnabled
                    Layout.fillWidth: true
                    spacing: 4
                    ValueRow {
                        label: qsTr("Cell size")
                        key: "infillCell"
                        step: 0.5
                        value: Hollow.infillCell
                        onCommitted: v => Hollow.setInfillCell(v)
                    }
                    ValueRow {
                        label: qsTr("Strut diameter")
                        key: "infillStrut"
                        value: Hollow.infillStrut
                        onCommitted: v => Hollow.setInfillStrut(v)
                    }
                    CheckBox {
                        objectName: "infillBraces"
                        text: qsTr("Cross braces")
                        checked: Hollow.infillBraces
                        onToggled: Hollow.setInfillBraces(checked)
                    }
                    Label {
                        objectName: "infillShare"
                        opacity: 0.7
                        text: qsTr("≈ %1 % of the cavity").arg(Math.round(Hollow.infillShare * 100))
                    }
                }
            }

            MenuSeparator { Layout.fillWidth: true }
            Label { text: qsTr("Drain holes"); font.bold: true }
            Button {
                objectName: "addHole"
                text: qsTr("Add hole")
                checkable: true
                checked: Hollow.adding
                Layout.fillWidth: true
                onToggled: Hollow.adding = checked
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("Clicks on a model place drain holes while this is on (H; Esc leaves it)")
            }
            ValueRow {
                label: qsTr("Diameter")
                key: "diameter"
                value: Hollow.holeDiameter
                onCommitted: v => Hollow.holeDiameter = v
            }
            Label { text: qsTr("Hole depth"); opacity: 0.85; Layout.topMargin: 4 }
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 10
                ButtonGroup { id: depthModeGroup }
                RadioButton {
                    objectName: "depthManual"
                    text: qsTr("Manual")
                    checked: !Hollow.holeThrough
                    ButtonGroup.group: depthModeGroup
                    onClicked: Hollow.holeThrough = false
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("A fixed depth")
                }
                RadioButton {
                    objectName: "depthThrough"
                    text: qsTr("Through")
                    checked: Hollow.holeThrough
                    ButtonGroup.group: depthModeGroup
                    onClicked: Hollow.holeThrough = true
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("The hole reaches the next surface inside the model (a cavity in the mesh or the Hollow cavity), plus the offset")
                }
            }
            ValueRow {
                visible: !Hollow.holeThrough
                Layout.leftMargin: 10
                label: qsTr("Depth")
                key: "depth"
                value: Hollow.holeDepth
                onCommitted: v => Hollow.holeDepth = v
            }
            ValueRow {
                visible: Hollow.holeThrough
                Layout.leftMargin: 10
                label: qsTr("Offset")
                key: "offset"
                value: Hollow.holeOffset
                onCommitted: v => Hollow.holeOffset = v
            }
            Slider {
                objectName: "offsetSlider"
                visible: Hollow.holeThrough
                Layout.fillWidth: true
                Layout.leftMargin: 10
                from: -10
                to: 10
                stepSize: 0.1
                snapMode: Slider.SnapAlways
                value: Hollow.holeOffset
                onMoved: Hollow.dragOffset(value)
                onPressedChanged: if (!pressed) Hollow.offsetDragEnded()
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("Shorter (left) or deeper (right) than the found depth; 0 in the middle")
            }
            Label {
                objectName: "activeDepth"
                visible: Hollow.activeDepth !== ""
                Layout.fillWidth: true
                opacity: 0.8
                // Reading the length unit re-evaluates the text (in the display unit) when it changes.
                text: qsTr("Active hole — %1").arg(Preferences.lengthUnit >= 0 ? Hollow.activeDepth : "")
            }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    objectName: "resetHoleDirection"
                    text: qsTr("Reset direction")
                    enabled: Hollow.selectedCount > 0
                    Layout.fillWidth: true
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("Point the selected holes along the surface normal again")
                    onClicked: Hollow.resetDirection()
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                opacity: 0.7
                font.pointSize: 8.5
                text: Hollow.growing
                      ? qsTr("E: click the model where a channel from the active hole should come out. Esc or right button stops.")
                      : Hollow.adding
                      ? qsTr("Add hole: click the model to place a drain hole (it becomes active); H or Esc returns to selecting. Drag a selected hole to move it and the handle at the end of its tail to tilt it, X or Delete removes, E adds channels to the active hole (for models printed on the plate).")
                      : qsTr("Click a model to select it, a hole to select the hole (Ctrl+click adds to the selection). Press Add hole (H) to place drain holes. Drag a selected hole to move it and the handle at the end of its tail to tilt it, X or Delete removes, E adds channels to the active hole.")
            }
            Label {
                objectName: "hollowMessage"
                visible: Hollow.message !== ""
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#ffcc80"
                text: Hollow.message
            }

            // Closed cavities (automatic check, see the View block).
            MenuSeparator { Layout.fillWidth: true; visible: Hollow.checkEnabled }
            RowLayout {
                Layout.fillWidth: true
                visible: Hollow.checkEnabled
                Label {
                    objectName: "trappedSummary"
                    Layout.fillWidth: true
                    font.bold: true
                    wrapMode: Text.WordWrap
                    color: Hollow.checked && Hollow.trapped.length > 0 ? "#ff8a80" : palette.windowText
                    text: Hollow.stale ? qsTr("%n closed cavity(ies), updating…", "", Hollow.trapped.length)
                          : !Hollow.checked ? qsTr("Trapped resin: checking…")
                          : Hollow.trapped.length === 0 ? qsTr("No closed cavities")
                          : qsTr("%n closed cavity(ies)", "", Hollow.trapped.length)
                }
                BusyIndicator {
                    running: Hollow.checking
                    visible: running
                    implicitWidth: 20
                    implicitHeight: 20
                }
            }
            ListView {
                objectName: "trappedList"
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(contentHeight, 160)
                visible: Hollow.checkEnabled && (Hollow.checked || Hollow.stale) && Hollow.trapped.length > 0
                opacity: Hollow.stale ? 0.5 : 1.0 // the last result while it is recomputed
                clip: true
                model: Hollow.trapped
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    padding: 2
                    text: qsTr("%1 · %2 mm³").arg(modelData.name).arg(modelData.volume.toFixed(0))
                    font.pointSize: 9
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("Show this cavity")
                    onClicked: Hollow.focusTrapped(index)
                }
            }
        }
    }
}
