import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Live view of the raw SpaceMouse deflection per axis, with the dead-zone band marked.
GridLayout {
    id: root

    property var axes: [0, 0, 0, 0, 0, 0]
    property real deadZone: 0.04
    readonly property var names: [qsTr("Pan X"), qsTr("Pan Y"), qsTr("Zoom"), qsTr("Tilt"), qsTr("Twist"), qsTr("Roll")]

    columns: 2
    columnSpacing: 10
    rowSpacing: 4

    Repeater {
        model: 6
        delegate: Item {
            required property int index
            Layout.columnSpan: 2
            Layout.fillWidth: true
            implicitHeight: 16

            Label {
                id: name
                text: root.names[index]
                width: 60
                anchors.verticalCenter: parent.verticalCenter
                opacity: 0.8
            }
            Rectangle {
                id: track
                anchors.left: name.right
                anchors.leftMargin: 10
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                height: 8
                radius: 2
                color: Qt.lighter(palette.window, 1.45)

                // Dead-zone band around the center.
                Rectangle {
                    height: parent.height
                    width: Math.max(1, parent.width * root.deadZone)
                    x: parent.width / 2 - width / 2
                    color: palette.mid
                    opacity: 0.6
                }
                // Deflection bar from the center.
                Rectangle {
                    readonly property real v: Math.max(-1, Math.min(1, root.axes[index] || 0))
                    readonly property bool active: Math.abs(v) > root.deadZone
                    height: parent.height
                    width: Math.abs(v) * parent.width / 2
                    x: v >= 0 ? parent.width / 2 : parent.width / 2 - width
                    radius: 2
                    color: active ? palette.highlight : palette.mid
                }
                Rectangle {
                    width: 1
                    height: parent.height + 4
                    anchors.centerIn: parent
                    color: palette.windowText
                    opacity: 0.4
                }
            }
        }
    }
}
