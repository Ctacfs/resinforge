import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A side panel that collapses to a narrow tab at its outer edge. The content keeps its width and stays visible
// (clipped away when collapsed), so the shortcuts defined in it keep working.
Item {
    id: root

    required property string title
    property bool collapsed: false
    property bool onLeft: true
    property real panelWidth: 300
    default property alias content: holder.data
    signal toggleRequested()

    readonly property real tabWidth: 22
    Layout.fillHeight: true
    Layout.preferredWidth: collapsed ? tabWidth : panelWidth
    Layout.minimumWidth: Layout.preferredWidth
    Layout.maximumWidth: Layout.preferredWidth
    Behavior on Layout.preferredWidth { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
    clip: true

    // Header strip with the panel's name and the collapse button on the inner side.
    Rectangle {
        id: header
        width: root.panelWidth
        height: 24
        x: root.onLeft ? 0 : root.width - width
        color: palette.window
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 2
            layoutDirection: root.onLeft ? Qt.LeftToRight : Qt.RightToLeft
            Label {
                text: root.title
                opacity: 0.6
                font.pixelSize: 11
                Layout.fillWidth: true
                horizontalAlignment: root.onLeft ? Text.AlignLeft : Text.AlignRight
                Layout.rightMargin: root.onLeft ? 0 : 6
            }
            ToolButton {
                objectName: root.objectName + "Collapse"
                text: root.onLeft ? "‹" : "›"
                implicitHeight: 22
                implicitWidth: 22
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("Hide the panel (%1)").arg(root.onLeft ? "Ctrl+[" : "Ctrl+]")
                onClicked: root.toggleRequested()
            }
        }
    }
    Item {
        id: holder
        width: root.panelWidth
        x: root.onLeft ? 0 : root.width - width
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
    }

    // Collapsed: a tab with an arrow and the rotated name, over the clipped content.
    Rectangle {
        objectName: root.objectName + "Tab"
        visible: root.collapsed
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        x: root.onLeft ? 0 : root.width - width
        width: root.tabWidth
        color: tabArea.containsMouse ? Qt.lighter(palette.window, 1.25) : palette.window
        Label {
            text: root.onLeft ? "›" : "‹"
            anchors.horizontalCenter: parent.horizontalCenter
            y: 4
            font.bold: true
        }
        Label {
            text: root.title
            anchors.centerIn: parent
            rotation: root.onLeft ? 90 : -90
            opacity: 0.8
        }
        MouseArea {
            id: tabArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.toggleRequested()
        }
        ToolTip.visible: tabArea.containsMouse
        ToolTip.delay: 500
        ToolTip.text: qsTr("Show the panel (%1)").arg(root.onLeft ? "Ctrl+[" : "Ctrl+]")
    }
}
