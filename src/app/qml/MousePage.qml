import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinTinker

ScrollView {
    id: page

    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        width: page.availableWidth
        spacing: 14

        GroupBox {
            title: qsTr("Buttons")
            Layout.fillWidth: true
            GridLayout {
                anchors.fill: parent
                columns: 2
                Label { text: qsTr("Orbit with") }
                ComboBox {
                    Layout.fillWidth: true
                    model: [qsTr("Left button (middle and right pan)"), qsTr("Middle button (left and right pan)")]
                    currentIndex: Preferences.mouseOrbitMiddle ? 1 : 0
                    onActivated: index => Preferences.mouseOrbitMiddle = index === 1
                }
                Label {
                    Layout.columnSpan: 2
                    text: qsTr("Hold Shift while dragging with the orbit button to pan.")
                    opacity: 0.7
                }
            }
        }

        GroupBox {
            title: qsTr("Wheel")
            Layout.fillWidth: true
            ColumnLayout {
                anchors.fill: parent
                CheckBox {
                    text: qsTr("Zoom towards the point under the cursor")
                    checked: Preferences.mouseZoomToCursor
                    onClicked: Preferences.mouseZoomToCursor = checked
                }
                CheckBox {
                    text: qsTr("Invert zoom direction")
                    checked: Preferences.mouseInvertWheel
                    onClicked: Preferences.mouseInvertWheel = checked
                }
            }
        }

        GroupBox {
            title: qsTr("Speed")
            Layout.fillWidth: true
            FactorSlider {
                anchors.fill: parent
                label: qsTr("Orbit speed")
                value: Preferences.mouseOrbitSpeed
                minimum: Preferences.minFactor
                maximum: Preferences.maxFactor
                onMoved: v => Preferences.mouseOrbitSpeed = v
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("Restore defaults")
                onClicked: Preferences.restoreDefaults("mouse")
            }
        }
    }
}
