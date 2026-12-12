import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinTinker

// Display units. Profiles, projects and exported files always keep millimeters and mm/s.
ScrollView {
    id: page

    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        width: page.availableWidth
        spacing: 14

        GroupBox {
            title: qsTr("Display units")
            Layout.fillWidth: true
            GridLayout {
                anchors.fill: parent
                columns: 2
                Label { text: qsTr("Length") }
                ComboBox {
                    objectName: "lengthUnitCombo"
                    model: [qsTr("Millimeters (mm)"), qsTr("Inches (in)")]
                    currentIndex: Preferences.lengthUnit
                    onActivated: index => Preferences.lengthUnit = index
                }
                Label { text: qsTr("Speed") }
                ComboBox {
                    objectName: "speedUnitCombo"
                    model: [qsTr("Millimeters per second (mm/s)"), qsTr("Millimeters per minute (mm/min)")]
                    currentIndex: Preferences.speedUnit
                    onActivated: index => Preferences.speedUnit = index
                }
                Label {
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.7
                    font.pixelSize: 12
                    text: qsTr("Lengths of models, the plate, supports and hollowing follow the length unit. Layer height, lift and retract heights, compensations and the pixel size stay in millimeters (µm), as in other resin slicers. Profiles, projects and exported files always keep millimeters and mm/s.")
                }
            }
        }

        Button {
            text: qsTr("Restore defaults")
            onClicked: Preferences.restoreDefaults("units")
        }
    }
}
