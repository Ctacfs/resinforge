import QtQuick

// View cube: turns with the camera (orthographic, from the viewport's camera basis); a click on a face turns the
// camera to that side, on an edge or a corner to the view between the adjoining faces.
Canvas {
    id: root

    required property var viewport

    width: 96
    height: 96

    // Faces: outward normal, text axes (u right, v up when seen head-on), label.
    readonly property var faces: [
        { n: [0, 0, 1], u: [1, 0, 0], v: [0, 1, 0], label: qsTr("Top") },
        { n: [0, 0, -1], u: [1, 0, 0], v: [0, -1, 0], label: qsTr("Bottom") },
        { n: [0, -1, 0], u: [1, 0, 0], v: [0, 0, 1], label: qsTr("Front") },
        { n: [0, 1, 0], u: [-1, 0, 0], v: [0, 0, 1], label: qsTr("Back") },
        { n: [1, 0, 0], u: [0, 1, 0], v: [0, 0, 1], label: qsTr("Right") },
        { n: [-1, 0, 0], u: [0, -1, 0], v: [0, 0, 1], label: qsTr("Left") }
    ]
    property var basis: viewport.viewBasis
    property int hovered: -1 // face index under the cursor
    onBasisChanged: requestPaint()
    onHoveredChanged: requestPaint()

    function dot(a, b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] }
    function scale() { return width * 0.27 }
    // Screen vector of a world direction (unit cube half-size 1).
    function proj(p) {
        const b = basis
        const s = scale()
        return [s * (p[0] * b[0] + p[1] * b[1] + p[2] * b[2]), -s * (p[0] * b[3] + p[1] * b[4] + p[2] * b[5])]
    }
    function facing(f) {
        const b = basis
        return f.n[0] * b[6] + f.n[1] * b[7] + f.n[2] * b[8]
    }
    // Face hit at a canvas point: {face, a, b} with a, b in [-1, 1] along u, v; null if none.
    function hitAt(x, y) {
        const cx = width / 2, cy = height / 2
        for (let i = 0; i < faces.length; ++i) {
            const f = faces[i]
            if (facing(f) <= 0.05)
                continue
            const o = proj(f.n), eu = proj(f.u), ev = proj(f.v)
            const dx = x - cx - o[0], dy = y - cy - o[1]
            const det = eu[0] * ev[1] - eu[1] * ev[0]
            if (Math.abs(det) < 1e-6)
                continue
            const a = (dx * ev[1] - dy * ev[0]) / det
            const bb = (eu[0] * dy - eu[1] * dx) / det
            if (Math.abs(a) <= 1 && Math.abs(bb) <= 1)
                return { face: i, a: a, b: bb }
        }
        return null
    }
    function directionAt(x, y) {
        const h = hitAt(x, y)
        if (!h)
            return null
        const f = faces[h.face]
        const d = [f.n[0], f.n[1], f.n[2]]
        const add = (t, k) => { d[0] += t[0] * k; d[1] += t[1] * k; d[2] += t[2] * k }
        if (h.a > 0.5) add(f.u, 1); else if (h.a < -0.5) add(f.u, -1)
        if (h.b > 0.5) add(f.v, 1); else if (h.b < -0.5) add(f.v, -1)
        return d
    }
    function clickAt(x, y) {
        const d = directionAt(x, y)
        if (d)
            viewport.turnView(d[0], d[1], d[2])
        return d !== null
    }

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        if (!basis || basis.length < 9)
            return
        const cx = width / 2, cy = height / 2
        for (let i = 0; i < faces.length; ++i) {
            const f = faces[i]
            const lit = facing(f)
            if (lit <= 0.05)
                continue
            const o = proj(f.n), eu = proj(f.u), ev = proj(f.v)
            const corner = (a, b) => [cx + o[0] + eu[0] * a + ev[0] * b, cy + o[1] + eu[1] * a + ev[1] * b]
            const c = [corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1)]
            ctx.beginPath()
            ctx.moveTo(c[0][0], c[0][1])
            for (let k = 1; k < 4; ++k)
                ctx.lineTo(c[k][0], c[k][1])
            ctx.closePath()
            const g = Math.round(70 + 90 * lit)
            ctx.fillStyle = i === hovered ? "rgb(80, 120, 170)" : "rgb(" + g + "," + (g + 4) + "," + (g + 12) + ")"
            ctx.fill()
            ctx.strokeStyle = "#20242a"
            ctx.lineWidth = 1
            ctx.stroke()
            // Label in the face plane: text space (x right along u, y down along -v), 100 units per cube half.
            ctx.save()
            ctx.setTransform(eu[0] / 100, eu[1] / 100, -ev[0] / 100, -ev[1] / 100, cx + o[0], cy + o[1])
            ctx.fillStyle = "#f0f0f0"
            ctx.font = "bold 40px sans-serif"
            ctx.textAlign = "center"
            ctx.textBaseline = "middle"
            ctx.fillText(f.label, 0, 0)
            ctx.restore()
        }
        // Axes from the cube's (-1, -1, -1) corner: X red, Y green, Z blue.
        const axes = [[[1, 0, 0], "#e05050", "X"], [[0, 1, 0], "#50c050", "Y"], [[0, 0, 1], "#5080f0", "Z"]]
        const base = proj([-1, -1, -1])
        for (const ax of axes) {
            const e = proj([-1 + 2.5 * ax[0][0], -1 + 2.5 * ax[0][1], -1 + 2.5 * ax[0][2]])
            ctx.beginPath()
            ctx.moveTo(cx + base[0], cy + base[1])
            ctx.lineTo(cx + e[0], cy + e[1])
            ctx.strokeStyle = ax[1]
            ctx.lineWidth = 2
            ctx.stroke()
            ctx.fillStyle = ax[1]
            ctx.font = "bold 11px sans-serif"
            ctx.fillText(ax[2], cx + e[0] + 2, cy + e[1] + 4)
        }
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: root.hovered >= 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
        onPositionChanged: mouse => {
            const h = root.hitAt(mouse.x, mouse.y)
            root.hovered = h ? h.face : -1
        }
        onExited: root.hovered = -1
        onClicked: mouse => root.clickAt(mouse.x, mouse.y)
    }
}
