import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ResinTinker

ScrollView {
    id: page

    property var viewport

    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        width: page.availableWidth
        spacing: 14

        Label {
            visible: !(page.viewport && page.viewport.spaceMouseConnected)
            text: qsTr("No SpaceMouse connected (spacenavd not running). Settings can still be changed.")
            wrapMode: Text.WordWrap
            opacity: 0.7
            Layout.fillWidth: true
        }

        GroupBox {
            title: qsTr("Navigation mode")
            Layout.fillWidth: true
            ColumnLayout {
                anchors.fill: parent
                RadioButton {
                    objectName: "smObjectMode"
                    text: qsTr("Object — the model follows the cap")
                    checked: !Preferences.smCameraMode
                    onClicked: Preferences.smCameraMode = false
                }
                RadioButton {
                    objectName: "smCameraMode"
                    text: qsTr("Camera — the cap moves the camera through the scene")
                    checked: Preferences.smCameraMode
                    onClicked: Preferences.smCameraMode = true
                }
                CheckBox {
                    text: qsTr("Allow roll (tilting the cap sideways banks the view)")
                    checked: Preferences.smRoll
                    onClicked: Preferences.smRoll = checked
                }
            }
        }

        GroupBox {
            title: qsTr("Speed")
            Layout.fillWidth: true
            ColumnLayout {
                anchors.fill: parent
                FactorSlider {
                    Layout.fillWidth: true
                    label: qsTr("Sensitivity")
                    value: Preferences.smSensitivity
                    minimum: Preferences.minFactor
                    maximum: Preferences.maxFactor
                    onMoved: v => Preferences.smSensitivity = v
                }
                FactorSlider {
                    Layout.fillWidth: true
                    label: qsTr("Pan and zoom speed")
                    value: Preferences.smTranslationSpeed
                    minimum: Preferences.minFactor
                    maximum: Preferences.maxFactor
                    onMoved: v => Preferences.smTranslationSpeed = v
                }
                FactorSlider {
                    Layout.fillWidth: true
                    label: qsTr("Rotation speed")
                    value: Preferences.smRotationSpeed
                    minimum: Preferences.minFactor
                    maximum: Preferences.maxFactor
                    onMoved: v => Preferences.smRotationSpeed = v
                }
                FactorSlider {
                    Layout.fillWidth: true
                    label: qsTr("Dead zone")
                    value: Preferences.smDeadZone
                    minimum: 0
                    maximum: Preferences.maxDeadZone
                    logarithmic: false
                    onMoved: v => Preferences.smDeadZone = v
                }
            }
        }

        GroupBox {
            title: qsTr("Invert axes")
            Layout.fillWidth: true
            GridLayout {
                anchors.fill: parent
                columns: 3
                CheckBox { text: qsTr("Pan X"); checked: Preferences.smInvertTx; onClicked: Preferences.smInvertTx = checked }
                CheckBox { text: qsTr("Pan Y"); checked: Preferences.smInvertTy; onClicked: Preferences.smInvertTy = checked }
                CheckBox { text: qsTr("Zoom"); checked: Preferences.smInvertTz; onClicked: Preferences.smInvertTz = checked }
                CheckBox { text: qsTr("Tilt"); checked: Preferences.smInvertRx; onClicked: Preferences.smInvertRx = checked }
                CheckBox { text: qsTr("Twist"); checked: Preferences.smInvertRy; onClicked: Preferences.smInvertRy = checked }
                CheckBox {
                    text: qsTr("Roll")
                    enabled: Preferences.smRoll
                    checked: Preferences.smInvertRz
                    onClicked: Preferences.smInvertRz = checked
                }
            }
        }

        GroupBox {
            title: qsTr("Live input")
            Layout.fillWidth: true
            AxisIndicator {
                anchors.fill: parent
                axes: page.viewport ? page.viewport.spaceMouseAxes : [0, 0, 0, 0, 0, 0]
                deadZone: Preferences.smDeadZone
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("Restore defaults")
                onClicked: Preferences.restoreDefaults("spacemouse")
            }
        }
    }
}
