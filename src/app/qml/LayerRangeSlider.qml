import QtQuick
import QtQuick.Controls

// Layer range slider on the right edge of the viewport (handle labels on its left): two handles cut the view by height
// (bottom and top layer). The scale is layers of the viewport's layer height; the ends mean no clip. View only.
// `single`: one handle over `singleCount` layers (the layer preview), label from `singleLabel`.
Item {
    id: root

    property var viewport: null
    property bool single: false
    property int singleCount: 0
    property int singleValue: 0
    property string singleLabel: ""
    signal singleMoved(int layer)

    implicitWidth: 92

    function nearerIsFirst(y) {
        const p = 1 - (y - slider.topPadding) / Math.max(1, slider.availableHeight) // 0 bottom .. 1 top
        const v = slider.from + p * (slider.to - slider.from)
        return Math.abs(v - slider.first.value) <= Math.abs(v - slider.second.value)
    }

    Slider {
        id: one
        objectName: root.single ? "previewLayerSlider" : ""
        visible: root.single
        orientation: Qt.Vertical
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 28
        from: 0
        to: Math.max(0, root.singleCount - 1)
        stepSize: 1
        snapMode: Slider.SnapAlways
        focusPolicy: Qt.NoFocus // the preview keeps the keys
        value: root.singleValue
        onMoved: root.singleMoved(Math.round(value))
        WheelHandler {
            orientation: Qt.Vertical
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: event => {
                const step = event.angleDelta.y > 0 ? 1 : (event.angleDelta.y < 0 ? -1 : 0)
                if (step !== 0)
                    root.singleMoved(Math.max(0, Math.min(root.singleCount - 1, root.singleValue + step)))
            }
        }
    }
    Label {
        objectName: root.single ? "previewLayerLabel" : ""
        visible: root.single && root.singleCount > 0
        x: one.x - width - 4
        y: one.y + (one.handle ? one.handle.y + one.handle.height / 2 : 0) - height / 2
        text: root.singleLabel
        horizontalAlignment: Text.AlignRight
        font.pixelSize: 11
        padding: 3
        color: "#e8e8e8"
        background: Rectangle { color: "#b0202020"; radius: 3 }
    }

    RangeSlider {
        id: slider
        visible: !root.single
        objectName: root.single ? "" : "layerRangeSlider"
        orientation: Qt.Vertical
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 28
        from: 0
        to: root.viewport.layerCount
        stepSize: 1
        snapMode: RangeSlider.SnapAlways
        first.value: root.viewport.clipLowLayer
        second.value: root.viewport.clipHighLayer
        first.onMoved: root.viewport.setClipLayers(Math.round(first.value), Math.round(second.value))
        second.onMoved: root.viewport.setClipLayers(Math.round(first.value), Math.round(second.value))

        WheelHandler {
            orientation: Qt.Vertical
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: event => {
                const step = event.angleDelta.y > 0 ? 1 : (event.angleDelta.y < 0 ? -1 : 0)
                if (step === 0)
                    return
                const lo = root.viewport.clipLowLayer, hi = root.viewport.clipHighLayer
                if (root.nearerIsFirst(point.position.y))
                    root.viewport.setClipLayers(Math.min(lo + step, hi - 1), hi)
                else
                    root.viewport.setClipLayers(lo, Math.max(hi + step, lo + 1))
            }
        }
        TapHandler {
            onDoubleTapped: eventPoint => {
                if (root.nearerIsFirst(eventPoint.position.y))
                    root.viewport.setClipLayers(0, root.viewport.clipHighLayer)
                else
                    root.viewport.setClipLayers(root.viewport.clipLowLayer, root.viewport.layerCount)
            }
        }
    }

    component HandleLabel: Label {
        required property int layerNo
        required property real handleY
        x: slider.x - width - 4
        y: slider.y + handleY - height / 2
        text: Preferences.lengthUnit < 0 ? "" : qsTr("%1\n%2").arg(layerNo).arg(Preferences.formatLength(layerNo * root.viewport.layerHeight, 2))
        font.pixelSize: 11
        padding: 3
        color: "#e8e8e8"
        background: Rectangle { color: "#b0202020"; radius: 3 }
    }
    HandleLabel {
        objectName: root.single ? "" : "clipHighLabel"
        visible: !root.single
        layerNo: root.viewport.clipHighLayer
        handleY: slider.second.handle ? slider.second.handle.y + slider.second.handle.height / 2 : 0
    }
    HandleLabel {
        objectName: root.single ? "" : "clipLowLabel"
        visible: !root.single && root.viewport.clipLowLayer > 0
        layerNo: root.viewport.clipLowLayer
        handleY: slider.first.handle ? slider.first.handle.y + slider.first.handle.height / 2 : 0
    }
}
