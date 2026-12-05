import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Collapsible section of a side panel.
ColumnLayout {
    id: root

    property string title
    property bool expanded: true
    // Optional toggle in the header (e.g. the free-transform gizmo of this section).
    property string toggleText: ""
    property string toggleToolTip: ""
    property bool toggleChecked: false
    property string toggleObjectName: ""
    signal toggleClicked()
    default property alias content: body.data

    spacing: 4

    RowLayout {
        Layout.fillWidth: true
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
        SegmentButton {
            objectName: root.toggleObjectName
            visible: root.toggleText !== ""
            text: root.toggleText
            selected: root.toggleChecked
            implicitWidth: 64
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: root.toggleToolTip
            onClicked: root.toggleClicked()
        }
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
