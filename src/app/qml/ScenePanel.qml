import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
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
                required property bool missing
                required property bool changed
                required property bool embedded
                required property bool linked
                required property int supportCount
                required property bool supportsChanged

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
                        color: row.missing || row.changed ? "#ffcc80" : "#ff8a80"
                        visible: row.outOfVolume || row.missing || row.changed
                        ToolTip.visible: warnHover.hovered
                        ToolTip.text: row.missing ? qsTr("File not found — right-click to locate it")
                                    : row.changed ? qsTr("The file changed since the project was saved")
                                    : qsTr("Outside the build volume")
                        HoverHandler { id: warnHover }
                    }
                    Label {
                        id: nameLabel
                        text: row.name
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                        font.bold: row.selected
                        font.italic: row.missing
                        opacity: row.missing ? 0.6 : 1
                    }
                    Label {
                        objectName: "supportsMark"
                        text: row.supportsChanged ? "⟂⚠" : "⟂"
                        visible: row.supportCount > 0
                        color: row.supportsChanged ? "#ffcc80" : palette.text
                        opacity: row.supportsChanged ? 1 : 0.6
                        ToolTip.visible: supHover.hovered
                        ToolTip.text: row.supportsChanged
                                      ? qsTr("%n support(s); tilted or scaled after the supports were placed", "",
                                             row.supportCount)
                                      : qsTr("%n support(s)", "", row.supportCount)
                        HoverHandler { id: supHover }
                    }
                    Label {
                        text: "📦"
                        visible: row.embedded
                        font.pixelSize: 11
                        ToolTip.visible: embHover.hovered
                        ToolTip.text: qsTr("Embedded in the project file")
                        HoverHandler { id: embHover }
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
                    if (!missing)
                        Scene.selectRow(index, Qt.application.keyboardModifiers)
                }
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: {
                        if (!row.missing && !row.selected)
                            Scene.selectRow(row.index, 0)
                        rowMenu.popup()
                    }
                }
                Menu {
                    id: rowMenu
                    MenuItem {
                        text: qsTr("Locate file…")
                        visible: row.missing
                        height: visible ? implicitHeight : 0
                        onTriggered: {
                            locateDialog.row = row.index
                            locateDialog.open()
                        }
                    }
                    MenuItem {
                        objectName: "embedMenuItem"
                        text: qsTr("Embed in project")
                        visible: !row.missing && !row.embedded
                        height: visible ? implicitHeight : 0
                        onTriggered: Project.setEmbedded(row.index, true)
                    }
                    MenuItem {
                        text: qsTr("Link to file")
                        visible: !row.missing && row.embedded && row.linked
                        height: visible ? implicitHeight : 0
                        onTriggered: Project.setEmbedded(row.index, false)
                    }
                    MenuItem {
                        text: qsTr("Delete")
                        onTriggered: Scene.removeAt(row.index)
                    }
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

        FileDialog {
            id: locateDialog
            property int row: -1
            title: qsTr("Locate model file")
            nameFilters: [qsTr("STL files (*.stl *.STL)"), qsTr("All files (*)")]
            onAccepted: Project.locate(row, selectedFile)
        }

        RowLayout {
            Layout.fillWidth: true
            Button {
                text: qsTr("Clear plate")
                Layout.fillWidth: true
                enabled: Scene.count > 0
                onClicked: Scene.clear()
            }
        }
    }
}
