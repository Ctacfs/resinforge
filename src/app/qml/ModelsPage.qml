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
            title: qsTr("Model units")
            Layout.fillWidth: true
            GridLayout {
                anchors.fill: parent
                columns: 2
                Label { text: qsTr("Default unit") }
                ComboBox {
                    objectName: "importUnitCombo"
                    Layout.fillWidth: true
                    model: [qsTr("Millimeters"), qsTr("Centimeters"), qsTr("Inches")]
                    currentIndex: Preferences.importDefaultUnit
                    onActivated: index => Preferences.importDefaultUnit = index
                }
                Label {
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("STL files carry no unit. New models are read in this unit; the unit of a loaded model can be changed in the Transform panel.")
                    opacity: 0.7
                }
            }
        }

        GroupBox {
            title: qsTr("Layout")
            Layout.fillWidth: true
            GridLayout {
                anchors.fill: parent
                columns: 3
                Label { text: qsTr("Spacing between models") }
                NumberField {
                    objectName: "modelSpacingSpin"
                    decimals: 0
                    step: 1
                    unitKind: "length"
                    value: Preferences.modelSpacing
                    onCommitted: v => Preferences.modelSpacing = Math.max(0, Math.min(Preferences.maxModelSpacing, v))
                }
                Label { text: Preferences.lengthLabel; opacity: 0.7 }
                Label {
                    Layout.columnSpan: 3
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("Used by Arrange and when placing added or duplicated models.")
                    opacity: 0.7
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("Restore defaults")
                onClicked: Preferences.restoreDefaults("models")
            }
        }
    }
}
