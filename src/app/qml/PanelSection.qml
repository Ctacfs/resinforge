import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Collapsible section of a side panel.
ColumnLayout {
    id: root

    property string title
    property bool expanded: true
    default property alias content: body.data

    spacing: 4

    ToolButton {
        Layout.fillWidth: true
        text: (root.expanded ? "▾  " : "▸  ") + root.title
        font.bold: true
        contentItem: Label {
            text: parent.text
            font: parent.font
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
        }
        onClicked: root.expanded = !root.expanded
    }

    ColumnLayout {
        id: body
        Layout.fillWidth: true
        Layout.leftMargin: 8
        Layout.rightMargin: 4
        visible: root.expanded
        spacing: 4
    }
}
