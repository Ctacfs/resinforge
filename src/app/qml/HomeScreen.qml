import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinTinker

// Home screen: actions, recent projects and recent models side by side.
Pane {
    id: home

    property bool canGoBack: false
    signal backRequested()
    signal newProjectRequested()
    signal openRequested()
    signal projectRequested(url url)
    signal modelRequested(url url)
    signal printersRequested()
    signal preferencesRequested()
    signal aboutRequested()
    signal filesDropped(var urls)

    padding: 0
    onVisibleChanged: if (visible) Home.refresh()

    function activate(card, isProject) {
        if (!card.exists) {
            missingDialog.path = card.path
            missingDialog.isProject = isProject
            missingDialog.open()
            return
        }
        const url = card.url
        if (isProject)
            home.projectRequested(url)
        else
            home.modelRequested(url)
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // --- Actions ---
        ColumnLayout {
            Layout.preferredWidth: 210
            Layout.maximumWidth: 210
            Layout.fillWidth: false
            Layout.fillHeight: true
            Layout.margins: 16
            spacing: 8
            Label { text: "ResinTinker"; font.pixelSize: 22; font.bold: true }
            Item { implicitHeight: 8 }
            Button { objectName: "homeBack"; Layout.fillWidth: true; visible: home.canGoBack; highlighted: true
                     text: qsTr("Back to the plate"); onClicked: home.backRequested() }
            Button { objectName: "homeNew"; Layout.fillWidth: true; text: qsTr("New project"); onClicked: home.newProjectRequested() }
            Button { objectName: "homeOpen"; Layout.fillWidth: true; text: qsTr("Open…"); onClicked: home.openRequested() }
            Item { implicitHeight: 8 }
            Button { Layout.fillWidth: true; text: qsTr("Printers…"); onClicked: home.printersRequested() }
            Button { Layout.fillWidth: true; text: qsTr("Preferences…"); onClicked: home.preferencesRequested() }
            Button { Layout.fillWidth: true; text: qsTr("About"); onClicked: home.aboutRequested() }
            Item { Layout.fillHeight: true }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.6
                font.pixelSize: 12
                text: qsTr("Drop STL files or a project anywhere on this screen to open them.")
            }
        }

        Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: palette.mid }

        // --- Projects and models ---
        Repeater {
            model: [
                { title: qsTr("Projects"), project: true },
                { title: qsTr("Models"), project: false }
            ]
            ColumnLayout {
                id: column
                required property var modelData
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1 // the two columns share the width equally
                Layout.fillHeight: true
                Layout.margins: 12
                spacing: 8
                Label { text: column.modelData.title; font.pixelSize: 16; font.bold: true }
                GridView {
                    id: grid
                    objectName: column.modelData.project ? "homeProjects" : "homeModels"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    cellWidth: 282
                    cellHeight: 244
                    boundsBehavior: Flickable.StopAtBounds
                    model: column.modelData.project ? Home.projects : Home.models
                    ScrollBar.vertical: ScrollBar {}
                    delegate: HomeCard {
                        required property var modelData
                        info: modelData
                        isProject: column.modelData.project
                        onActivated: home.activate(modelData, column.modelData.project)
                        onRemoveRequested: column.modelData.project ? Home.removeProject(modelData.path)
                                                                    : Home.removeModel(modelData.path)
                    }
                    Label {
                        anchors.centerIn: parent
                        visible: grid.count === 0
                        width: parent.width - 40
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        opacity: 0.55
                        text: column.modelData.project ? qsTr("Saved and opened projects appear here.")
                                                       : qsTr("Model files you open appear here.")
                    }
                }
            }
        }
    }

    DropArea {
        anchors.fill: parent
        onEntered: drag => drag.accepted = drag.hasUrls
        onDropped: drop => { if (drop.hasUrls) home.filesDropped(drop.urls) }
    }

    Dialog {
        id: missingDialog
        objectName: "homeMissingDialog"
        property string path: ""
        property bool isProject: false
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: qsTr("File not found")
        Label { text: qsTr("%1 no longer exists. Remove it from the list?").arg(missingDialog.path); wrapMode: Text.Wrap; width: 420 }
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: isProject ? Home.removeProject(path) : Home.removeModel(path)
    }
}
