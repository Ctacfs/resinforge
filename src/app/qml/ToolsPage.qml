import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import ResinTinker

// External programs ResinTinker can hand files to.
ScrollView {
    id: page

    contentWidth: availableWidth
    clip: true

    property string testMessage: ""

    ColumnLayout {
        width: page.availableWidth
        spacing: 14

        GroupBox {
            title: qsTr("UVtools")
            Layout.fillWidth: true
            ColumnLayout {
                anchors.fill: parent
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        id: pathField
                        objectName: "uvtoolsPathField"
                        Layout.fillWidth: true
                        placeholderText: qsTr("Automatic")
                        text: Preferences.uvtoolsPath
                        selectByMouse: true
                        onEditingFinished: Preferences.uvtoolsPath = text
                    }
                    Button {
                        text: qsTr("Browse…")
                        onClicked: uvtoolsDialog.open()
                    }
                }
                Label {
                    objectName: "uvtoolsFoundLabel"
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: 12
                    color: Preferences.uvtoolsFound === "" ? "#ff8a80" : palette.windowText
                    text: Preferences.uvtoolsFound !== ""
                          ? qsTr("Found: %1").arg(Preferences.uvtoolsFound)
                          : (Preferences.uvtoolsPath !== "" ? qsTr("Not an executable file.") : qsTr("Not found."))
                }
                RowLayout {
                    Button {
                        objectName: "uvtoolsTestButton"
                        text: qsTr("Test")
                        enabled: Preferences.uvtoolsFound !== ""
                        onClicked: {
                            const err = Preferences.testUvtools()
                            page.testMessage = err === "" ? qsTr("UVtools started.") : err
                        }
                    }
                    Label {
                        text: page.testMessage
                        font.pixelSize: 12
                        opacity: 0.8
                    }
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.7
                    font.pixelSize: 12
                    text: qsTr("Used by \"Open in UVtools\" in the Slice panel. Leave empty to look for uvtools on the PATH, UVtools AppImages in ~/Applications, ~/.local/bin and /opt, and the Windows install folders.")
                }
                Label {
                    Layout.fillWidth: true
                    font.pixelSize: 12
                    text: "<a href=\"https://github.com/sn4k3/UVtools/releases\">" + qsTr("Get UVtools") + "</a>"
                    textFormat: Text.StyledText
                    linkColor: "#80cbc4"
                    onLinkActivated: link => Qt.openUrlExternally(link)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
            }
        }

        Button {
            text: qsTr("Restore defaults")
            onClicked: Preferences.restoreDefaults("tools")
        }
    }

    FileDialog {
        id: uvtoolsDialog
        title: qsTr("UVtools executable")
        fileMode: FileDialog.OpenFile
        onAccepted: Preferences.setUvtoolsUrl(selectedFile)
    }
}
