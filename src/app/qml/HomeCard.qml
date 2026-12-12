import QtQuick
import QtQuick.Controls

// A recent project or model on the Home screen: preview, name, details over the card on hover.
Item {
    id: card

    required property var info
    property bool isProject: false
    signal activated()
    signal removeRequested()

    width: 180
    height: 170
    opacity: info.exists ? 1 : 0.5

    function formatTime(seconds) {
        const h = Math.floor(seconds / 3600)
        const m = Math.round((seconds % 3600) / 60)
        return h > 0 ? qsTr("%1 h %2 min").arg(h).arg(m) : qsTr("%1 min").arg(m)
    }
    function detailLines() {
        const d = card.info
        const lines = [d.folder]
        if (!d.exists)
            return lines.concat([qsTr("File not found")])
        if (d.used)
            lines.push(qsTr("Used: %1").arg(d.used))
        if (d.modified)
            lines.push(qsTr("Modified: %1").arg(d.modified))
        if (d.size)
            lines.push(qsTr("Size: %1").arg(d.size))
        if (card.isProject) {
            if (d.models >= 0)
                lines.push(qsTr("%n model(s)", "", d.models))
            if (d.missingModels > 0)
                lines.push(qsTr("⚠ %n missing model(s)", "", d.missingModels))
            if (d.printer)
                lines.push(d.printer)
            if (d.resin)
                lines.push(d.resin)
            if (d.printSeconds >= 0 && d.layers >= 0)
                lines.push(qsTr("%1 · %2 layers").arg(formatTime(d.printSeconds)).arg(d.layers))
        } else {
            if (d.triangles >= 0)
                lines.push(qsTr("%L1 triangles").arg(d.triangles))
            if (d.sizeX >= 0)
                lines.push(qsTr("%1 × %2 × %3 mm").arg(d.sizeX.toFixed(1)).arg(d.sizeY.toFixed(1)).arg(d.sizeZ.toFixed(1)))
        }
        if (d.error)
            lines.push(d.error)
        return lines
    }

    Rectangle {
        anchors.fill: parent
        radius: 4
        color: hover.hovered ? Qt.lighter(palette.base, 1.4) : palette.base
        border.color: hover.hovered ? palette.highlight : palette.mid
    }
    Image {
        id: preview
        x: 4; y: 4
        width: parent.width - 8
        height: 135
        source: card.info.preview
        cache: false
        asynchronous: true
        fillMode: Image.PreserveAspectFit
        sourceSize.width: 360
        sourceSize.height: 270
        visible: status === Image.Ready
    }
    Label {
        anchors.centerIn: preview
        visible: preview.status !== Image.Ready
        text: !card.info.exists ? qsTr("File not found") : card.info.pending ? "…" : (card.isProject ? "▣" : "◆")
        font.pixelSize: card.info.exists && !card.info.pending ? 36 : 14
        opacity: 0.5
    }
    Label {
        objectName: "cardName"
        x: 6
        y: 142
        width: parent.width - 12
        text: card.info.name
        elide: Text.ElideMiddle
        horizontalAlignment: Text.AlignHCenter
    }
    // Details over the card while hovered (no animation).
    Rectangle {
        objectName: "cardDetails"
        anchors.fill: parent
        anchors.margins: 1
        radius: 4
        visible: hover.hovered
        color: Qt.rgba(0.08, 0.09, 0.11, 0.92)
        Column {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 2
            Label {
                width: parent.width
                text: card.info.name
                font.bold: true
                elide: Text.ElideMiddle
            }
            Repeater {
                model: card.detailLines()
                Label {
                    required property string modelData
                    width: parent.width
                    text: modelData
                    font.pixelSize: 11
                    wrapMode: Text.WrapAnywhere
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    opacity: 0.85
                }
            }
        }
    }
    HoverHandler { id: hover }
    TapHandler {
        acceptedButtons: Qt.LeftButton
        onTapped: card.activated()
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: menu.popup()
    }
    Menu {
        id: menu
        MenuItem { text: qsTr("Open"); enabled: card.info.exists; onTriggered: card.activated() }
        MenuItem { text: qsTr("Show in folder"); onTriggered: Home.showInFolder(card.info.path) }
        MenuItem { text: qsTr("Remove from list"); onTriggered: card.removeRequested() }
    }
}
