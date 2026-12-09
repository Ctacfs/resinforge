import QtQuick
import QtQuick.Controls

// Numeric text field: accepts "." and ",", commits on Enter or focus loss, Escape or invalid input
// reverts, arrow keys, the mouse wheel and the ▲/▼ arrows step the value (Shift: ×10; holding an arrow repeats).
// Emits committed(value);
// the owner applies it and feeds the result back through `value`.
TextField {
    id: root

    // `value`, `decimals`, `step` and the committed value are in stored units (mm, mm/s). With a unitKind of
    // "length" or "speed" the field shows and takes the Preferences display unit (inch, mm/min) and converts back.
    property real value: 0
    property int decimals: 2
    property real step: 1
    property string unitKind: ""
    property bool editingText: false

    signal committed(real value)

    // Untyped on purpose (no qmlcachegen C++ for these; see SlicePanel.isSupported).
    function toShown(v) {
        if (unitKind === "length")
            return Preferences.showLength(v)
        if (unitKind === "speed")
            return Preferences.showSpeed(v)
        return v
    }
    function toStored(v) {
        if (unitKind === "length")
            return Preferences.typedLength(v)
        if (unitKind === "speed")
            return Preferences.typedSpeed(v)
        return v
    }
    function shownDecimals() {
        // Read the unit so a unit change re-formats the text.
        const u = Preferences.lengthUnit + Preferences.speedUnit
        if (unitKind === "length")
            return Preferences.lengthDecimals(decimals)
        if (unitKind === "speed")
            return Preferences.speedDecimals(decimals)
        return decimals + 0 * u
    }
    function shownStep() {
        if (unitKind === "length")
            return Preferences.lengthStep(step)
        if (unitKind === "speed")
            return Preferences.speedStep(step)
        return step
    }
    function format(v) {
        const d = shownDecimals()
        const s = Number(toShown(v)).toFixed(d)
        return s === "-" + Number(0).toFixed(d) ? Number(0).toFixed(d) : s
    }
    function reformat() {
        if (!editingText)
            text = format(value)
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
        committed(toStored(v))
    }
    function stepBy(direction, modifiers) {
        const base = editingText && !isNaN(parsed()) ? parsed() : toShown(value)
        editingText = false
        committed(toStored(base + direction * shownStep() * ((modifiers & Qt.ShiftModifier) ? 10 : 1)))
    }

    Connections {
        target: Preferences
        enabled: root.unitKind !== ""
        function onUnitsChanged() { root.reformat() }
    }

    text: format(value)
    horizontalAlignment: TextInput.AlignRight
    selectByMouse: true
    implicitWidth: 90
    rightPadding: arrows.width + 6

    onValueChanged: reformat()
    onDecimalsChanged: reformat()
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

    // Step arrows for people who do not use the wheel on fields. No focus: clicking them does not commit the text
    // through focus loss first; stepBy takes a valid typed value as its base.
    Column {
        id: arrows
        anchors.right: parent.right
        anchors.rightMargin: 3
        anchors.verticalCenter: parent.verticalCenter
        spacing: 1
        visible: root.enabled && !root.readOnly
        Repeater {
            model: [1, -1]
            delegate: AbstractButton {
                required property int modelData
                objectName: modelData > 0 ? "stepUp" : "stepDown"
                width: 13
                height: Math.max(8, (root.height - 8) / 2)
                focusPolicy: Qt.NoFocus
                autoRepeat: true
                autoRepeatDelay: 400
                autoRepeatInterval: 80
                onClicked: root.stepBy(modelData, 0)
                background: Rectangle {
                    radius: 2
                    color: parent.pressed ? "#55ffffff" : (parent.hovered ? "#33ffffff" : "transparent")
                }
                contentItem: Text {
                    text: parent.modelData > 0 ? "▲" : "▼"
                    font.pixelSize: 7
                    color: root.palette.text
                    opacity: parent.hovered ? 1 : 0.55
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
