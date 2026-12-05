import QtQuick
import QtQuick.Controls

// Button of a small option group; the selected one is drawn in the highlight color.
Button {
    id: root

    property bool selected: false

    implicitWidth: Math.max(40, contentItem.implicitWidth + 16)
    contentItem: Label {
        text: root.text
        font.bold: root.selected
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: root.selected ? root.palette.highlightedText : root.palette.buttonText
        opacity: root.enabled ? 1 : 0.4
    }
    background: Rectangle {
        implicitHeight: 26
        radius: 3
        color: root.selected ? root.palette.highlight : (root.down ? root.palette.mid : root.palette.button)
        border.color: root.palette.mid
    }
}
