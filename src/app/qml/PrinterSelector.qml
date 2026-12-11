import QtQuick
import QtQuick.Controls
import ResinForge

// Top-bar printer list: built-in and user profiles, then "Manage printers…". Switching applies at once.
ComboBox {
    id: root

    signal manageRequested()

    readonly property string manageId: "__manage__"

    implicitWidth: Math.max(200, implicitContentWidth + 40)
    textRole: "label"
    valueRole: "id"
    model: {
        const items = Printers.profiles.map(p => ({
            id: p.id,
            label: p.name + (p.builtin ? (p.experimental ? "  " + qsTr("(experimental)") : "") : "  ✎")
        }))
        items.push({ id: root.manageId, label: qsTr("Manage printers…") })
        return items
    }
    currentIndex: Math.max(0, indexOfValue(Printers.currentId))
    displayText: Printers.currentName

    ToolTip.visible: hovered && !popup.visible
    ToolTip.text: qsTr("Printer: plate size, resolution and output format (✎ marks your own profiles; experimental printers are not yet tested on the machine)")

    onActivated: index => {
        if (valueAt(index) === manageId) {
            currentIndex = Qt.binding(() => Math.max(0, indexOfValue(Printers.currentId)))
            manageRequested()
        } else {
            Printers.select(valueAt(index))
        }
    }

    // indexOfValue() is not reactive: re-evaluate when the list or the current printer changes.
    Connections {
        target: Printers
        function onProfilesChanged() { root.currentIndex = Qt.binding(() => Math.max(0, root.indexOfValue(Printers.currentId))) }
        function onCurrentChanged() { root.currentIndex = Qt.binding(() => Math.max(0, root.indexOfValue(Printers.currentId))) }
    }
}
