import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinTinker

// Transform mode side panel: Move, Rotate, Scale, then Apply / Reset and the build volume warning.
Pane {
    id: root

    objectName: "transformPanel"
    padding: 8

    ColumnLayout {
        anchors.fill: parent
        spacing: 6

        // With models on the plate but no single selection: a hint; per-model controls are disabled,
        // plate-wide ones (Arrange) stay usable.
        Label {
            objectName: "transformHint"
            Layout.fillWidth: true
            Layout.topMargin: 4
            Layout.bottomMargin: 4
            visible: Transform.hint !== ""
            text: Transform.hint
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: 15
            opacity: 0.6
        }

        ScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                width: scroll.availableWidth
                spacing: 10

                PanelSection {
                    title: qsTr("Move")
                    Layout.fillWidth: true
                    toggleText: qsTr("Free")
                    toggleObjectName: "gizmoToggle1"
                    toggleToolTip: qsTr("Free move: drag the handles in the view (G)")
                    toggleChecked: Transform.gizmoMode === 1
                    onToggleClicked: Transform.toggleGizmo(1)

                    Repeater {
                        model: 3
                        RowLayout {
                            required property int index
                            Layout.fillWidth: true
                            enabled: Transform.hasModel
                            AxisLabel { axis: index }
                            NumberField {
                                objectName: "pos" + index
                                Layout.fillWidth: true
                                value: [Transform.posX, Transform.posY, Transform.posZ][index]
                                enabled: index < 2 || !Transform.keepOnPlate
                                unitKind: "length"
                                onCommitted: v => Transform.setPosition(index, v)
                            }
                            Label { text: Preferences.lengthLabel; opacity: 0.7; Layout.preferredWidth: 28 }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        enabled: Transform.hasModel
                        Button {
                            text: qsTr("Center")
                            Layout.fillWidth: true
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Put the model in the middle of the plate (X = Y = 0)")
                            onClicked: Transform.center()
                        }
                        Button {
                            text: qsTr("Drop to plate")
                            Layout.fillWidth: true
                            enabled: !Transform.keepOnPlate && Transform.posZ > 0
                            onClicked: Transform.dropToPlate()
                        }
                    }
                    CheckBox {
                        enabled: Transform.hasModel
                        text: qsTr("Keep on plate")
                        checked: Transform.keepOnPlate
                        onClicked: Transform.setKeepOnPlate(checked)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        enabled: Scene.count > 0
                        Button {
                            objectName: "arrangeButton"
                            text: qsTr("Arrange")
                            Layout.fillWidth: true
                            ToolTip.visible: hovered
                            ToolTip.delay: 600
                            ToolTip.text: qsTr("Lay out all models in rows on the plate")
                            onClicked: Scene.arrange()
                        }
                        Label { text: qsTr("spacing") ; opacity: 0.7 }
                        NumberField {
                            objectName: "arrangeSpacing"
                            implicitWidth: 56
                            decimals: 1
                            value: Preferences.modelSpacing
                            unitKind: "length"
                            onCommitted: v => Preferences.saveModelSpacing(v)
                        }
                        Label { text: Preferences.lengthLabel; opacity: 0.7 }
                    }
                }

                PanelSection {
                    title: qsTr("Rotate")
                    Layout.fillWidth: true
                    toggleText: qsTr("Free")
                    toggleObjectName: "gizmoToggle2"
                    toggleToolTip: qsTr("Free rotate: drag the handles in the view (R)")
                    toggleChecked: Transform.gizmoMode === 2
                    onToggleClicked: Transform.toggleGizmo(2)
                    enabled: Transform.hasModel

                    Repeater {
                        model: 3
                        RowLayout {
                            required property int index
                            Layout.fillWidth: true
                            AxisLabel { axis: index }
                            NumberField {
                                objectName: "rot" + index
                                Layout.fillWidth: true
                                value: [Transform.rotX, Transform.rotY, Transform.rotZ][index]
                                onCommitted: v => Transform.setRotation(index, v)
                            }
                            Label { text: "°"; opacity: 0.7 }
                            Button {
                                text: "−" + Transform.rotationStep
                                implicitWidth: 46
                                onClicked: Transform.rotateStep(index, -1)
                            }
                            Button {
                                text: "+" + Transform.rotationStep
                                implicitWidth: 46
                                onClicked: Transform.rotateStep(index, 1)
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("Step") }
                        NumberField {
                            implicitWidth: 56
                            decimals: 1
                            value: Transform.rotationStep
                            onCommitted: v => Transform.rotationStep = v
                        }
                        Label { text: "°"; opacity: 0.7 }
                        Item { Layout.fillWidth: true }
                        Repeater {
                            model: [90, 45, 15]
                            SegmentButton {
                                required property int modelData
                                text: modelData + "°"
                                selected: Transform.rotationStep === modelData
                                onClicked: Transform.rotationStep = modelData
                            }
                        }
                    }
                }

                PanelSection {
                    title: qsTr("Scale")
                    Layout.fillWidth: true
                    toggleText: qsTr("Free")
                    toggleObjectName: "gizmoToggle3"
                    toggleToolTip: qsTr("Free scale: drag the handles in the view (S)")
                    toggleChecked: Transform.gizmoMode === 3
                    onToggleClicked: Transform.toggleGizmo(3)
                    enabled: Transform.hasModel

                    Repeater {
                        model: 3
                        RowLayout {
                            required property int index
                            Layout.fillWidth: true
                            AxisLabel { axis: index }
                            NumberField {
                                objectName: "scale" + index
                                Layout.fillWidth: true
                                decimals: 1
                                value: [Transform.scaleX, Transform.scaleY, Transform.scaleZ][index]
                                onCommitted: v => Transform.setScalePercent(index, v)
                            }
                            Label { text: "%"; opacity: 0.7 }
                            NumberField {
                                objectName: "size" + index
                                Layout.fillWidth: true
                                value: [Transform.sizeX, Transform.sizeY, Transform.sizeZ][index]
                                unitKind: "length"
                                onCommitted: v => Transform.setSize(index, v)
                            }
                            Label { text: Preferences.lengthLabel; opacity: 0.7; Layout.preferredWidth: 28 }
                        }
                    }
                    CheckBox {
                        text: qsTr("Proportional")
                        checked: Transform.proportional
                        onClicked: Transform.proportional = checked
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("Model units") }
                        Item { Layout.fillWidth: true }
                        Repeater {
                            model: [qsTr("mm"), qsTr("cm"), qsTr("inch")]
                            SegmentButton {
                                required property int index
                                required property string modelData
                                text: modelData
                                implicitWidth: 48
                                selected: Transform.unit === index
                                onClicked: Transform.setUnit(index)
                            }
                        }
                    }
                }
            }
        }

        Label {
            objectName: "volumeWarning"
            Layout.fillWidth: true
            visible: Transform.outOfVolume
            text: "⚠ " + Transform.volumeWarning
            wrapMode: Text.Wrap
            color: "#ff8a80"
        }

        RowLayout {
            Layout.fillWidth: true
            Button {
                text: qsTr("Apply")
                Layout.fillWidth: true
                enabled: Transform.canApply
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Make the current rotation and scale the new starting point (0°, 100%)")
                onClicked: Transform.apply()
            }
            Button {
                text: qsTr("Reset")
                Layout.fillWidth: true
                enabled: Transform.canApply
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Return rotation and scale to the starting point")
                onClicked: Transform.reset()
            }
        }
    }
}
