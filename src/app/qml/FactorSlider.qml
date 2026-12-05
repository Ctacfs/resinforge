import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A labeled slider for a positive factor with a logarithmic scale (min..max), e.g. 0.1 .. 5.0.
// The slider never owns the value: it shows `value` and reports changes through `moved(newValue)`,
// so bindings to the preference stay intact.
RowLayout {
    id: root

    property string label
    property real value: 1
    property real minimum: 0.1
    property real maximum: 5
    property bool logarithmic: true
    property int decimals: 2
    signal moved(real newValue)

    function toSlider(v) {
        if (!logarithmic)
            return (v - minimum) / (maximum - minimum)
        return Math.log(v / minimum) / Math.log(maximum / minimum)
    }
    function fromSlider(t) {
        if (!logarithmic)
            return minimum + t * (maximum - minimum)
        return minimum * Math.pow(maximum / minimum, t)
    }

    spacing: 10

    Label {
        text: root.label
        Layout.preferredWidth: 150
    }
    Slider {
        id: slider
        Layout.fillWidth: true
        from: 0
        to: 1
        value: root.toSlider(root.value)
        onMoved: root.moved(Number(root.fromSlider(value).toFixed(root.decimals)))
    }
    Label {
        text: root.value.toFixed(root.decimals)
        horizontalAlignment: Text.AlignRight
        Layout.preferredWidth: 44
        font.features: { "tnum": 1 }
    }
}
