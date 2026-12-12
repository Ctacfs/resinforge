import QtQuick
import QtQuick.Controls
import ResinTinker

// Frame, slicing and process statistics for checking the performance targets (toggle with F12). The process numbers
// are sampled once per second, only while the overlay is shown.
Rectangle {
    id: root
    objectName: "perfOverlay"

    required property var viewport
    readonly property string text: label.text

    width: column.implicitWidth + 20
    height: column.implicitHeight + 16
    radius: 4
    color: "#cc101215"

    ProcessStats {
        id: process
        active: root.visible
    }

    function gpuLine() {
        const ms = root.viewport.gpuTimeMs
        if (!(ms > 0))
            return "— (no GPU timestamps from " + root.viewport.graphicsApi + ")"
        // Share of the last second the GPU spent on this window's frames.
        const load = Math.min(100, ms * root.viewport.fps / 10)
        return ms.toFixed(2) + " ms · " + load.toFixed(0) + " %"
    }
    function sliceLine() {
        const s = Slicing.stats
        if (!Slicing.hasResult || s.sliceSeconds === undefined)
            return "—"
        return Number(s.sliceSeconds).toFixed(2) + " s · " + (s.layers || 0) + " layers"
    }

    Column {
        id: column
        anchors.centerIn: parent
        spacing: 2
        Label {
            id: label
            font.family: "monospace"
            font.pixelSize: 12
            text: [
                "API:        " + root.viewport.graphicsApi,
                "FPS:        " + root.viewport.fps.toFixed(0),
                "Frame time: " + root.viewport.frameTimeMs.toFixed(2) + " ms",
                "GPU:        " + root.gpuLine(),
                "Frames:     " + root.viewport.frameCount,
                "Triangles:  " + root.viewport.triangleCount.toLocaleString(Qt.locale("C"), "f", 0),
                "Last load:  " + (root.viewport.lastLoadMs > 0 ? root.viewport.lastLoadMs.toFixed(0) + " ms" : "—"),
                "Last slice: " + root.sliceLine(),
                "Memory:     " + process.residentMb.toFixed(0) + " MB",
                "CPU:        " + process.cpuPercent.toFixed(0) + " % of " + process.cores + " cores · "
                    + process.cpuSeconds.toFixed(1) + " s total"
            ].join("\n")
        }
    }
}
