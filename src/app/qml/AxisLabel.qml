import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// "X" / "Y" / "Z" label in the conventional axis colors.
Label {
    property int axis: 0
    text: ["X", "Y", "Z"][axis]
    font.bold: true
    color: ["#e06c6c", "#7cc47c", "#6c9be0"][axis]
    Layout.preferredWidth: 14
}
