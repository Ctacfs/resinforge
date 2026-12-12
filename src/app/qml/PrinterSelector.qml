import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinTinker

// Top-bar printer list: the button shows the full name; the list groups the profiles by vendor (vendor heading,
// then the profile names without the vendor), then "Manage printers…". The list is as wide as its longest entry. Switching applies at once.
ComboBox {
    id: root

    signal manageRequested()

    readonly property string manageId: "__manage__"

    // Entry label inside its vendor group: the profile name without the vendor prefix (two profiles of one model
    // stay apart).
    function entryLabel(p) {
        let label = p.name
        if (p.vendor && label.startsWith(p.vendor + " "))
            label = label.substring(p.vendor.length + 1)
        if (!p.builtin)
            label += "  ✎"
        else if (p.experimental)
            label += "  " + qsTr("(experimental)")
        return label
    }

    implicitWidth: Math.max(200, implicitContentWidth + 40)
    textRole: "label"
    valueRole: "id"
    model: {
        const groups = []
        const byVendor = {}
        for (const p of Printers.profiles) {
            const vendor = p.vendor || qsTr("Other")
            if (!byVendor[vendor]) {
                byVendor[vendor] = []
                groups.push(vendor)
            }
            byVendor[vendor].push({ id: p.id, label: root.entryLabel(p), full: p.name, header: false })
        }
        const items = []
        for (const v of groups) {
            items.push({ id: "__vendor__" + v, label: v, full: v, header: true })
            for (const e of byVendor[v])
                items.push(e)
        }
        items.push({ id: root.manageId, label: qsTr("Manage printers…"), full: "", header: false })
        return items
    }
    currentIndex: Math.max(0, indexOfValue(Printers.currentId))
    displayText: Printers.currentName

    FontMetrics { id: metrics; font: root.font }
    readonly property real listWidth: {
        let w = 0
        for (const e of model)
            w = Math.max(w, metrics.advanceWidth(e.label) + (e.header ? 0 : 20))
        return w + 40
    }

    popup.width: Math.max(root.width, root.listWidth)
    // The selector sits at the right edge of the window: a wider list grows to the left.
    popup.x: root.width - popup.width

    delegate: ItemDelegate {
        required property var modelData
        required property int index
        width: ListView.view ? ListView.view.width : implicitWidth
        enabled: !modelData.header
        highlighted: root.highlightedIndex === index
        leftPadding: modelData.header || modelData.id === root.manageId ? 12 : 28
        font.bold: modelData.header || modelData.id === Printers.currentId
        text: modelData.label
        opacity: modelData.header ? 0.7 : 1
        contentItem: Label {
            id: entryText
            text: parent.text
            font: parent.font
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
        ToolTip.visible: hovered && entryText.truncated
        ToolTip.text: modelData.full
    }

    ToolTip.visible: hovered && !popup.visible
    ToolTip.text: qsTr("Printer: plate size, resolution and output format (✎ marks your own profiles; experimental printers are not yet tested on the machine)")

    onActivated: index => {
        const id = valueAt(index)
        if (id === manageId) {
            currentIndex = Qt.binding(() => Math.max(0, indexOfValue(Printers.currentId)))
            manageRequested()
        } else if (id.startsWith("__vendor__")) {
            currentIndex = Qt.binding(() => Math.max(0, indexOfValue(Printers.currentId)))
        } else {
            Printers.select(id)
        }
    }

    // indexOfValue() is not reactive: re-evaluate when the list or the current printer changes.
    Connections {
        target: Printers
        function onProfilesChanged() { root.currentIndex = Qt.binding(() => Math.max(0, root.indexOfValue(Printers.currentId))) }
        function onCurrentChanged() { root.currentIndex = Qt.binding(() => Math.max(0, root.indexOfValue(Printers.currentId))) }
    }
}
