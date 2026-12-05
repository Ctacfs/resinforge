import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Non-modal hint with an action button and a dismiss button.
Rectangle {
    id: root

    property alias text: label.text
    property alias actionText: actionButton.text

    signal actionTriggered()
    signal dismissed()

    width: Math.min(layout.implicitWidth + 24, parent ? parent.width - 40 : 600)
    height: layout.implicitHeight + 16
    radius: 6
    color: "#2e4a6b"
    border.color: "#4a72a0"

    RowLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: 8
        anchors.leftMargin: 12
        spacing: 10
        Label {
            id: label
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: "#e8f1ff"
        }
        Button {
            id: actionButton
            onClicked: root.actionTriggered()
        }
        ToolButton {
            text: "✕"
            onClicked: root.dismissed()
        }
    }
}
