import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinTinker

// View block of the left panel: per-category visible / semi-transparent / hidden, the transparency of
// semi-transparent categories, view commands and the SpaceMouse status. Display only (see openspec "view-panel").
ColumnLayout {
    id: root

    property var viewport // ViewportItem (SpaceMouse status)
    property Action fitAction
    property Action resetAction

    spacing: 4

    Repeater {
        // Order matches resintinker::core::ViewCategory.
        model: [
            { name: "models", label: qsTr("Models") },
            { name: "plate", label: qsTr("Plate") },
            { name: "raft", label: qsTr("Raft") },
            { name: "stems", label: qsTr("Support stems") },
            { name: "tips", label: qsTr("Support tips") },
            { name: "holes", label: qsTr("Drain holes") }
        ]
        RowLayout {
            id: catRow
            required property var modelData
            required property int index
            readonly property int mode: Preferences.viewModes[index]
            objectName: "view_" + modelData.name
            Layout.fillWidth: true
            spacing: 2
            Label {
                text: catRow.modelData.label
                Layout.fillWidth: true
                elide: Text.ElideRight
                opacity: catRow.mode === 2 ? 0.5 : 1
            }
            Repeater {
                model: [
                    { glyph: "●", tip: qsTr("Visible") },
                    { glyph: "◐", tip: qsTr("Semi-transparent") },
                    { glyph: "○", tip: qsTr("Hidden") }
                ]
                SegmentButton {
                    required property var modelData
                    required property int index
                    objectName: "view_" + catRow.modelData.name + "_" + index
                    text: modelData.glyph
                    implicitWidth: 30
                    selected: catRow.mode === index
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: modelData.tip
                    onClicked: Preferences.setViewMode(catRow.index, index)
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        Label { text: qsTr("Opacity") }
        Slider {
            objectName: "viewOpacity"
            Layout.fillWidth: true
            from: 0.1
            to: 0.9
            stepSize: 0.05
            value: Preferences.viewOpacity
            onMoved: Preferences.viewOpacity = value
            ToolTip.visible: hovered || pressed
            ToolTip.text: qsTr("Opacity of semi-transparent objects: %1 %").arg(Math.round(value * 100))
        }
        Label {
            text: Math.round(Preferences.viewOpacity * 100) + " %"
            Layout.preferredWidth: 36
            horizontalAlignment: Text.AlignRight
            opacity: 0.7
        }
    }

    // Supports-mode aids.
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        CheckBox {
            objectName: "viewOverhangs"
            text: qsTr("Overhangs")
            checked: Preferences.viewOverhangs
            onToggled: Preferences.viewOverhangs = checked
            Layout.fillWidth: true
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: qsTr("In the Supports mode, tint downward faces flatter than this angle from the horizontal")
        }
        SpinBox {
            objectName: "viewOverhangAngle"
            from: 10
            to: 80
            stepSize: 5
            editable: true
            enabled: Preferences.viewOverhangs
            value: Math.round(Preferences.viewOverhangAngle)
            onValueModified: Preferences.viewOverhangAngle = value
            textFromValue: v => v + "°"
            valueFromText: t => parseInt(t)
            Layout.preferredWidth: 96
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        CheckBox {
            objectName: "viewIslands"
            text: qsTr("Islands")
            checked: Preferences.viewIslands
            onToggled: Preferences.viewIslands = checked
            Layout.fillWidth: true
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: qsTr("Check for islands automatically after changes (regions that start printing in the air)")
        }
        SpinBox {
            objectName: "viewIslandMinPixels"
            from: 1
            to: 100
            editable: true
            enabled: Preferences.viewIslands
            value: Preferences.viewIslandMinPixels
            onValueModified: Preferences.viewIslandMinPixels = value
            textFromValue: v => v + " px"
            valueFromText: t => parseInt(t)
            Layout.preferredWidth: 96
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: qsTr("Minimum island size in pixels; smaller regions are ignored as anti-aliasing specks")
        }
    }
    CheckBox {
        objectName: "viewTrapped"
        text: qsTr("Trapped resin")
        checked: Preferences.viewTrapped
        onToggled: Preferences.viewTrapped = checked
        Layout.fillWidth: true
        ToolTip.visible: hovered
        ToolTip.delay: 500
        ToolTip.text: qsTr("In the Hollow mode, check for closed cavities automatically after changes (resin trapped without a drain hole)")
    }
    CheckBox {
        objectName: "viewCursorSection"
        text: qsTr("Section under the cursor")
        checked: Preferences.viewCursorSection
        onToggled: Preferences.viewCursorSection = checked
        Layout.fillWidth: true
        ToolTip.visible: hovered
        ToolTip.delay: 500
        ToolTip.text: qsTr("Outline and area of the layer at the height of the point under the cursor")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        Button {
            Layout.fillWidth: true
            action: root.fitAction
            text: qsTr("Fit")
        }
        Button {
            Layout.fillWidth: true
            action: root.resetAction
            text: qsTr("Reset view")
        }
    }

    Label {
        objectName: "spaceMouseStatus"
        readonly property bool connected: root.viewport ? root.viewport.spaceMouseConnected : false
        text: connected ? qsTr("SpaceMouse ● connected") : qsTr("SpaceMouse ○ not connected")
        opacity: connected ? 0.9 : 0.45
        ToolTip.visible: smHover.hovered
        ToolTip.text: connected ? qsTr("Connected via spacenavd") : qsTr("No SpaceMouse (spacenavd not running)")
        HoverHandler { id: smHover }
    }
}
