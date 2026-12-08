import QtQuick
import QtQuick.Controls

// Layer range slider on the right edge of the viewport (handle labels on its left): two handles cut the view by height (bottom and top
// layer). The scale is layers of the viewport's layer height; the ends mean no clip. View only.
Item {
    id: root

    required property var viewport

    implicitWidth: 92

    function nearerIsFirst(y) {
        const p = 1 - (y - slider.topPadding) / Math.max(1, slider.availableHeight) // 0 bottom .. 1 top
        const v = slider.from + p * (slider.to - slider.from)
        return Math.abs(v - slider.first.value) <= Math.abs(v - slider.second.value)
    }

    RangeSlider {
        id: slider
        objectName: "layerRangeSlider"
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
        text: qsTr("%1\n%2 mm").arg(layerNo).arg((layerNo * root.viewport.layerHeight).toFixed(2))
        font.pixelSize: 11
        padding: 3
        color: "#e8e8e8"
        background: Rectangle { color: "#b0202020"; radius: 3 }
    }
    HandleLabel {
        objectName: "clipHighLabel"
        layerNo: root.viewport.clipHighLayer
        handleY: slider.second.handle ? slider.second.handle.y + slider.second.handle.height / 2 : 0
    }
    HandleLabel {
        objectName: "clipLowLabel"
        visible: root.viewport.clipLowLayer > 0
        layerNo: root.viewport.clipLowLayer
        handleY: slider.first.handle ? slider.first.handle.y + slider.first.handle.height / 2 : 0
    }
}
