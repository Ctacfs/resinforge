import QtQuick
import QtQuick.Controls

// Frame statistics for checking the performance targets (toggle with F12).
Rectangle {
    id: root

    required property var viewport

    width: column.implicitWidth + 20
    height: column.implicitHeight + 16
    radius: 4
    color: "#cc101215"

    Column {
        id: column
        anchors.centerIn: parent
        spacing: 2
        Label {
            font.family: "monospace"
            font.pixelSize: 12
            text: [
                "API:        " + root.viewport.graphicsApi,
                "FPS:        " + root.viewport.fps.toFixed(0),
                "Frame time: " + root.viewport.frameTimeMs.toFixed(2) + " ms",
                "Frames:     " + root.viewport.frameCount,
                "Triangles:  " + root.viewport.triangleCount.toLocaleString(Qt.locale("C"), "f", 0),
                "Last load:  " + (root.viewport.lastLoadMs > 0 ? root.viewport.lastLoadMs.toFixed(0) + " ms" : "—")
            ].join("\n")
        }
    }
}
