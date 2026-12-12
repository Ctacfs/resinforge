import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinTinker

// Settings shared by mouse and SpaceMouse navigation.
ScrollView {
    id: page

    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        width: page.availableWidth
        spacing: 14

        GroupBox {
            title: qsTr("Orbit center")
            Layout.fillWidth: true
            ColumnLayout {
                anchors.fill: parent
                CheckBox {
                    objectName: "navDoubleClickPivot"
                    text: qsTr("Double-click on a model sets the orbit center")
                    checked: Preferences.navDoubleClickPivot
                    onClicked: Preferences.navDoubleClickPivot = checked
                }
                CheckBox {
                    objectName: "navShowPivot"
                    text: qsTr("Show the orbit center while navigating")
                    checked: Preferences.navShowPivot
                    onClicked: Preferences.navShowPivot = checked
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("Mouse and SpaceMouse rotate around the orbit center and zoom towards it. "
                               + "Fit and Reset view move it back to the middle of the view.")
                    opacity: 0.7
                }
            }
        }

        GroupBox {
            title: qsTr("Close range")
            Layout.fillWidth: true
            GridLayout {
                anchors.fill: parent
                columns: 3
                Label { text: qsTr("Minimum speed distance") }
                SpinBox {
                    objectName: "navCloseRangeSpin"
                    from: Preferences.minCloseRange
                    to: Preferences.maxCloseRange
                    value: Math.round(Preferences.navCloseRange)
                    editable: true
                    onValueModified: Preferences.navCloseRange = value
                }
                Label { text: qsTr("mm"); opacity: 0.7 }
                Label {
                    Layout.columnSpan: 3
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("Zoom and pan slow down near the orbit center, but never below the speed "
                               + "they have at this distance. Smaller values give finer control up close.")
                    opacity: 0.7
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("Restore defaults")
                onClicked: Preferences.restoreDefaults("navigation")
            }
        }
    }
}
