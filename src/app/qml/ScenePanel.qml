import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinForge

// Left panel (all modes): the models on the plate.
Pane {
    id: root

    objectName: "scenePanel"
    padding: 8

    ColumnLayout {
        anchors.fill: parent
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: qsTr("Models")
                font.bold: true
                Layout.fillWidth: true
            }
            Label {
                text: Scene.count > 0 ? Scene.count : ""
                opacity: 0.6
            }
        }

        ListView {
            id: list
            objectName: "modelList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Scene.models
            focus: true
            keyNavigationEnabled: false
            ScrollBar.vertical: ScrollBar {}

            Keys.onDeletePressed: Scene.removeSelected()
            Keys.onEscapePressed: Scene.clearSelection()

            delegate: ItemDelegate {
                id: row
                required property int index
                required property string name
                required property bool outOfVolume
                required property bool selected
                required property var triangles

                width: ListView.view.width
                highlighted: selected
                padding: 4
                leftPadding: 6
                ToolTip.visible: hovered && nameLabel.truncated
                ToolTip.text: name
                ToolTip.delay: 600

                contentItem: RowLayout {
                    spacing: 4
                    Label {
                        text: "⚠"
                        color: "#ff8a80"
                        visible: row.outOfVolume
                        ToolTip.visible: warnHover.hovered
                        ToolTip.text: qsTr("Outside the build volume")
                        HoverHandler { id: warnHover }
                    }
                    Label {
                        id: nameLabel
                        text: row.name
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                        font.bold: row.selected
                    }
                    ToolButton {
                        text: "✕"
                        implicitWidth: 28
                        implicitHeight: 24
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Delete")
                        onClicked: Scene.removeAt(row.index)
                    }
                }

                onClicked: {
                    list.forceActiveFocus()
                    Scene.selectRow(index, Qt.application.keyboardModifiers)
                }
            }

            Label {
                anchors.fill: parent
                anchors.margins: 8
                visible: Scene.count === 0
                text: qsTr("No models yet.\nOpen (Ctrl+O) or drop STL files here.")
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                opacity: 0.55
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Button {
                text: qsTr("Arrange")
                Layout.fillWidth: true
                enabled: Scene.count > 0
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Lay out all models in rows on the plate")
                onClicked: Scene.arrange()
            }
            Button {
                text: qsTr("Clear plate")
                Layout.fillWidth: true
                enabled: Scene.count > 0
                onClicked: Scene.clear()
            }
        }
    }
}
