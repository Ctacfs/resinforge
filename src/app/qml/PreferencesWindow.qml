import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Non-modal preferences window: section list on the left, page on the right.
// Every change applies immediately and is saved automatically.
ApplicationWindow {
    id: root

    property var viewport

    objectName: "preferencesWindow"
    title: qsTr("Preferences — ResinForge")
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

    Shortcut {
        sequences: [StandardKey.Close, "Escape"]
        onActivated: root.close()
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        ListView {
            id: sections
            Layout.preferredWidth: 170
            Layout.fillHeight: true
            model: [qsTr("SpaceMouse"), qsTr("Mouse")]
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

            SpaceMousePage { viewport: root.viewport }
            MousePage {}
        }
    }
}
