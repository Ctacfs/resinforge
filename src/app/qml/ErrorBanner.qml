import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Non-modal error message that hides itself after a while.
Rectangle {
    id: root

    function show(message) {
        label.text = message
        visible = true
        hideTimer.restart()
    }

    visible: false
    width: Math.min(layout.implicitWidth + 24, parent ? parent.width - 40 : 600)
    height: layout.implicitHeight + 16
    radius: 6
    color: "#7a2e2e"
    border.color: "#b04a4a"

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
            color: "#ffecec"
        }
        ToolButton {
            text: "✕"
            onClicked: root.visible = false
        }
    }

    Timer {
        id: hideTimer
        interval: 10000
        onTriggered: root.visible = false
    }
}
