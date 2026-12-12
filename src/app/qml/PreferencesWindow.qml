import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinTinker

// Non-modal preferences window: section list on the left, page on the right.
// Changes are previewed immediately; OK/Apply save them, Cancel (or closing the window) reverts.
ApplicationWindow {
    id: root

    property var viewport

    objectName: "preferencesWindow"
    title: qsTr("Preferences — ResinTinker")
    width: 760
    height: 720
    minimumWidth: 600
    minimumHeight: 420
    modality: Qt.NonModal

    function showAndRaise() {
        show()
        raise()
        requestActivate()
    }

    // Closing without OK/Apply (Cancel, Esc, window close button) discards unsaved changes.
    onClosing: Preferences.revert()

    Shortcut {
        sequences: [StandardKey.Close, "Escape"]
        onActivated: root.close()
    }

    footer: DialogButtonBox {
        standardButtons: DialogButtonBox.Ok | DialogButtonBox.Cancel | DialogButtonBox.Apply
        Component.onCompleted: standardButton(DialogButtonBox.Apply).enabled = Qt.binding(() => Preferences.dirty)
        onAccepted: {
            Preferences.apply()
            root.close()
        }
        onRejected: root.close()
        onApplied: Preferences.apply()
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        ListView {
            id: sections
            Layout.preferredWidth: 170
            Layout.fillHeight: true
            model: [qsTr("Navigation"), qsTr("SpaceMouse"), qsTr("Mouse"), qsTr("Models"), qsTr("Project"), qsTr("Units"), qsTr("External tools")]
            currentIndex: 0
            topMargin: 8
            delegate: ItemDelegate {
                required property int index
                required property string modelData
                width: ListView.view.width
                text: modelData
                highlighted: ListView.isCurrentItem
                onClicked: sections.currentIndex = index
            }
        }

        Rectangle {
            Layout.fillHeight: true
            implicitWidth: 1
            color: palette.mid
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            currentIndex: sections.currentIndex

            NavigationPage {}
            SpaceMousePage { viewport: root.viewport }
            MousePage {}
            ModelsPage {}
            ProjectPage {}
            UnitsPage {}
            ToolsPage {}
        }
    }
}
