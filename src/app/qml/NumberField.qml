import QtQuick
import QtQuick.Controls

// Numeric text field: accepts "." and ",", commits on Enter or focus loss, Escape or invalid input
// reverts, arrow keys and the mouse wheel step the value (Shift: ×10). Emits committed(value);
// the owner applies it and feeds the result back through `value`.
TextField {
    id: root

    property real value: 0
    property int decimals: 2
    property real step: 1
    property bool editingText: false

    signal committed(real value)

    function format(v) {
        const s = Number(v).toFixed(decimals)
        return s === "-" + Number(0).toFixed(decimals) ? Number(0).toFixed(decimals) : s
    }
    function parsed() {
        const t = text.trim().replace(",", ".")
        if (t.length === 0)
            return NaN
        const v = Number(t)
        return isFinite(v) ? v : NaN
    }
    function revert() {
        editingText = false
        text = format(value)
    }
    function commit() {
        if (!editingText)
            return
        const v = parsed()
        editingText = false
        if (isNaN(v)) {
            text = format(value)
            return
        }
        text = format(value) // shown until the owner reports the applied value
        committed(v)
    }
    function stepBy(direction, modifiers) {
        const base = editingText && !isNaN(parsed()) ? parsed() : value
        editingText = false
        committed(base + direction * step * ((modifiers & Qt.ShiftModifier) ? 10 : 1))
    }

    text: format(value)
    horizontalAlignment: TextInput.AlignRight
    selectByMouse: true
    implicitWidth: 76

    onValueChanged: if (!editingText) text = format(value)
    onTextEdited: editingText = true
    onAccepted: commit()
    onEditingFinished: commit()
    onActiveFocusChanged: if (activeFocus) selectAll()

    Keys.onEscapePressed: event => { revert(); selectAll() }
    Keys.onUpPressed: event => stepBy(1, event.modifiers)
    Keys.onDownPressed: event => stepBy(-1, event.modifiers)

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        enabled: root.enabled
        onWheel: wheel => {
            const d = wheel.angleDelta.y !== 0 ? wheel.angleDelta.y : wheel.angleDelta.x
            if (d !== 0)
                root.stepBy(d > 0 ? 1 : -1, wheel.modifiers)
        }
    }
}
