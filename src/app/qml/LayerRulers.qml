import QtQuick
import QtQuick.Controls

// Rulers along the top and left edges of the layer preview, in mm from the plate's front-left corner (X to the
// right, Y up). They follow the preview's zoom and pan; the cursor is marked on both and its position shown in the
// corner where they meet.
Item {
    id: root

    required property var preview
    // Cursor in this item's coordinates (null: outside).
    property var cursor: null

    readonly property real topSize: 20
    readonly property real leftSize: 34
    readonly property rect img: preview.imageRect
    // Pixels per mm (0 without a result).
    readonly property real scale: preview.plateWidthMm > 0 ? img.width / preview.plateWidthMm : 0
    // Smallest step keeping labels at least 50 px apart.
    readonly property real step: {
        const steps = [0.1, 0.5, 1, 5, 10, 50, 100]
        for (const s of steps)
            if (s * scale >= 50)
                return s
        return 100
    }
    readonly property real cursorXmm: cursor ? (cursor.x - img.x) / scale : 0
    readonly property real cursorYmm: cursor ? (img.y + img.height - cursor.y) / scale : 0

    function label(v) {
        return step < 1 ? v.toFixed(1) : v.toFixed(0)
    }

    onImgChanged: { top.requestPaint(); left.requestPaint() }
    onCursorChanged: { top.requestPaint(); left.requestPaint() }

    Canvas {
        id: top
        objectName: "rulerTop"
        x: root.leftSize
        width: root.width - root.leftSize
        height: root.topSize
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.fillStyle = "#1c1f24"
            ctx.fillRect(0, 0, width, height)
            if (root.scale <= 0)
                return
            ctx.strokeStyle = "#8a94a3"
            ctx.fillStyle = "#c8ced8"
            ctx.font = "10px sans-serif"
            ctx.lineWidth = 1
            const minor = root.step / 5
            const x0 = root.img.x - x // plate X = 0 in canvas coordinates
            const first = Math.ceil((0 - x0) / root.scale / minor) * minor
            const last = (width - x0) / root.scale
            ctx.beginPath()
            for (let v = first; v <= last; v += minor) {
                const px = Math.round(x0 + v * root.scale) + 0.5
                const major = Math.abs(v / root.step - Math.round(v / root.step)) < 1e-6
                ctx.moveTo(px, height)
                ctx.lineTo(px, major ? 4 : height - 5)
                if (major)
                    ctx.fillText(root.label(v), px + 3, 11)
            }
            ctx.stroke()
            if (root.cursor) {
                ctx.strokeStyle = "#ffd54f"
                ctx.beginPath()
                const cx = Math.round(root.cursor.x - x) + 0.5
                ctx.moveTo(cx, 0)
                ctx.lineTo(cx, height)
                ctx.stroke()
            }
        }
    }

    Canvas {
        id: left
        objectName: "rulerLeft"
        y: root.topSize
        width: root.leftSize
        height: root.height - root.topSize
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.fillStyle = "#1c1f24"
            ctx.fillRect(0, 0, width, height)
            if (root.scale <= 0)
                return
            ctx.strokeStyle = "#8a94a3"
            ctx.fillStyle = "#c8ced8"
            ctx.font = "10px sans-serif"
            ctx.lineWidth = 1
            const minor = root.step / 5
            const y0 = root.img.y + root.img.height - y // plate Y = 0 (front edge) in canvas coordinates
            const first = Math.ceil((y0 - height) / root.scale / minor) * minor
            const last = y0 / root.scale
            ctx.beginPath()
            for (let v = first; v <= last; v += minor) {
                const py = Math.round(y0 - v * root.scale) + 0.5
                const major = Math.abs(v / root.step - Math.round(v / root.step)) < 1e-6
                ctx.moveTo(width, py)
                ctx.lineTo(major ? 4 : width - 5, py)
                if (major) {
                    ctx.save()
                    ctx.translate(11, py - 3)
                    ctx.rotate(-Math.PI / 2)
                    ctx.fillText(root.label(v), 0, 0)
                    ctx.restore()
                }
            }
            ctx.stroke()
            if (root.cursor) {
                ctx.strokeStyle = "#ffd54f"
                ctx.beginPath()
                const cy = Math.round(root.cursor.y - y) + 0.5
                ctx.moveTo(0, cy)
                ctx.lineTo(width, cy)
                ctx.stroke()
            }
        }
    }

    // Corner: cursor position in mm.
    Rectangle {
        width: root.leftSize
        height: root.topSize
        color: "#1c1f24"
    }
    Label {
        objectName: "rulerReadout"
        visible: root.cursor !== null && root.scale > 0
        x: root.leftSize + 6
        y: root.topSize + 4
        text: qsTr("X %1  Y %2 mm").arg(root.cursorXmm.toFixed(2)).arg(root.cursorYmm.toFixed(2))
        padding: 3
        color: "#ffe08a"
        background: Rectangle { color: "#d0202020"; radius: 3 }
    }
}
