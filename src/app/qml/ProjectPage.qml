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
            title: qsTr("Crash recovery")
            Layout.fillWidth: true
            GridLayout {
                anchors.fill: parent
                columns: 3
                CheckBox {
                    objectName: "autosaveCheck"
                    Layout.columnSpan: 3
                    text: qsTr("Save a recovery copy while there are unsaved changes")
                    checked: Preferences.projectAutosave
                    onToggled: Preferences.projectAutosave = checked
                }
                Label { text: qsTr("Every"); enabled: Preferences.projectAutosave }
                SpinBox {
                    objectName: "autosaveMinutesSpin"
                    enabled: Preferences.projectAutosave
                    from: 1
                    to: 30
                    value: Preferences.projectAutosaveMinutes
                    editable: true
                    onValueModified: Preferences.projectAutosaveMinutes = value
                }
                Label { text: qsTr("minutes"); opacity: 0.7; enabled: Preferences.projectAutosave }
                Label {
                    Layout.columnSpan: 3
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("After an unexpected exit, ResinTinker offers to restore the last recovery copy at the next start. Copies are written in the background and removed on a normal exit.")
                    opacity: 0.7
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("Restore defaults")
                onClicked: Preferences.restoreDefaults("project")
            }
        }
    }
}
