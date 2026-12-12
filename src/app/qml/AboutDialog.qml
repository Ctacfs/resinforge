import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Help → About: version, Qt version, license with a link to the source, third-party notices.
Dialog {
    id: root
    objectName: "aboutDialog"

    property var info: ({})

    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    title: qsTr("About ResinTinker")
    width: Math.min(620, parent ? parent.width - 40 : 620)
    height: Math.min(560, parent ? parent.height - 40 : 560)
    standardButtons: Dialog.Close

    ColumnLayout {
        anchors.fill: parent
        spacing: 8
        RowLayout {
            spacing: 14
            Image {
                source: "qrc:/icons/io.github.deepfoundry.ResinTinker-256.png"
                sourceSize: Qt.size(72, 72)
                Layout.preferredWidth: 72
                Layout.preferredHeight: 72
            }
            ColumnLayout {
                spacing: 2
                Label {
                    objectName: "aboutVersion"
                    text: qsTr("ResinTinker %1").arg(root.info.version || "")
                    font.pixelSize: 20
                    font.bold: true
                }
                Label { text: qsTr("Slicer for MSLA resin 3D printers"); opacity: 0.8 }
                Label { text: qsTr("Qt %1").arg(root.info.qtVersion || ""); opacity: 0.7 }
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            textFormat: Text.StyledText
            text: qsTr("Free software under the GNU Affero General Public License v3.0 or later. Source code: %1")
                      .arg("<a href=\"" + (root.info.source || "") + "\">" + (root.info.source || "") + "</a>")
            onLinkActivated: link => Qt.openUrlExternally(link)
            HoverHandler { cursorShape: parent.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
        }
        Label { text: qsTr("Third-party components"); font.bold: true; Layout.topMargin: 4 }
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            TextArea {
                objectName: "aboutNotices"
                readOnly: true
                wrapMode: TextEdit.Wrap
                font.family: "monospace"
                font.pixelSize: 11
                text: root.info.notices || ""
            }
        }
    }
}
