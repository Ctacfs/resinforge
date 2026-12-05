import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import ResinForge

ApplicationWindow {
    id: window

    property url initialFile
    property bool openPreferencesOnStart: false

    width: 1400
    height: 900
    visible: true
    title: viewport.hasModel ? viewport.modelName + " — ResinForge" : "ResinForge"

    Component.onCompleted: {
        if (initialFile.toString() !== "")
            viewport.loadFile(initialFile)
        if (openPreferencesOnStart)
            preferencesAction.trigger()
    }

    Action {
        id: openAction
        text: qsTr("&Open…")
        shortcut: StandardKey.Open
        onTriggered: fileDialog.open()
    }
    Action {
        id: fitAction
        text: qsTr("&Fit to View")
        shortcut: "F"
        onTriggered: viewport.fitView()
    }
    Action {
        id: resetAction
        text: qsTr("&Reset View")
        shortcut: "Home"
        onTriggered: viewport.resetView()
    }
    Action {
        id: overlayAction
        text: qsTr("&Performance Overlay")
        shortcut: "F12"
        checkable: true
    }
    Action {
        id: preferencesAction
        text: qsTr("&Preferences…")
        shortcut: "Ctrl+,"  // Qt maps Ctrl to Cmd on macOS
        onTriggered: {
            if (!preferencesLoader.active)
                preferencesLoader.active = true
            preferencesLoader.item.showAndRaise()
        }
    }
    Action {
        id: quitAction
        text: qsTr("&Quit")
        shortcut: StandardKey.Quit
        onTriggered: Qt.quit()
    }

    menuBar: MenuBar {
        Menu {
            title: qsTr("&File")
            MenuItem { action: openAction }
            MenuSeparator {}
            MenuItem { action: quitAction }
        }
        Menu {
            title: qsTr("&Edit")
            MenuItem { action: preferencesAction }
        }
        Menu {
            title: qsTr("&View")
            MenuItem { action: fitAction }
            MenuItem { action: resetAction }
            MenuSeparator {}
            MenuItem { action: overlayAction }
        }
    }

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 6
            anchors.rightMargin: 10
            spacing: 2
            ToolButton { action: openAction; text: qsTr("Open…") }
            ToolSeparator {}
            ToolButton { action: fitAction; text: qsTr("Fit") }
            ToolButton { action: resetAction; text: qsTr("Reset view") }
            Item { Layout.fillWidth: true }
            Label {
                text: viewport.spaceMouseConnected ? qsTr("SpaceMouse ●") : qsTr("SpaceMouse ○")
                opacity: viewport.spaceMouseConnected ? 0.9 : 0.4
                ToolTip.visible: smHover.hovered
                ToolTip.text: viewport.spaceMouseConnected ? qsTr("Connected via spacenavd")
                                                           : qsTr("No SpaceMouse (spacenavd not running)")
                HoverHandler { id: smHover }
            }
            ToolSeparator {}
            Label { text: viewport.printerName; opacity: 0.7 }
        }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Open model")
        nameFilters: [qsTr("STL files (*.stl *.STL)"), qsTr("All files (*)")]
        onAccepted: viewport.loadFile(selectedFile)
    }

    Viewport {
        id: viewport
        objectName: "viewport"
        anchors.fill: parent
        focus: true
        onLoadFailed: message => errorBanner.show(message)
    }

    DropArea {
        anchors.fill: parent
        onEntered: drag => drag.accepted = drag.hasUrls
        onDropped: drop => {
            if (drop.hasUrls)
                viewport.loadFile(drop.urls[0])
        }
    }

    Label {
        anchors.centerIn: parent
        visible: !viewport.hasModel && !viewport.loading
        text: qsTr("Open a model (Ctrl+O) or drop an STL file here")
        font.pixelSize: 18
        opacity: 0.55
    }

    BusyIndicator {
        anchors.centerIn: parent
        running: viewport.loading
        visible: running
    }

    ErrorBanner {
        id: errorBanner
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 12
    }

    // Created on first use; kept afterwards so reopening raises the same window.
    Loader {
        id: preferencesLoader
        active: false
        sourceComponent: PreferencesWindow {
            viewport: viewport
            transientParent: window
        }
    }

    PerfOverlay {
        viewport: viewport
        visible: overlayAction.checked
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 12
    }
}
