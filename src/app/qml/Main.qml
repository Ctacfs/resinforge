import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import ResinForge

ApplicationWindow {
    id: window

    property url initialFile
    property bool openPreferencesOnStart: false
    // Active workspace mode: "transform", "supports" or "slice".
    property string mode: "transform"

    width: 1400
    height: 900
    visible: true
    title: Scene.count > 0 ? Scene.title + " — ResinForge" : "ResinForge"

    Component.onCompleted: {
        if (initialFile.toString() !== "")
            viewport.loadFile(initialFile)
        if (openPreferencesOnStart)
            preferencesAction.trigger()
    }

    // Free-transform gizmo (Transform mode). Text fields take letter keys first.
    Shortcut {
        sequence: "G"
        enabled: window.mode === "transform"
        onActivated: Transform.toggleGizmo(1)
    }
    Shortcut {
        sequence: "R"
        enabled: window.mode === "transform"
        onActivated: Transform.toggleGizmo(2)
    }
    Shortcut {
        sequence: "S"
        enabled: window.mode === "transform"
        onActivated: Transform.toggleGizmo(3)
    }
    Shortcut {
        // Only while a gizmo is active; otherwise Esc clears the selection.
        sequence: "Esc"
        enabled: window.mode === "transform" && Transform.gizmoMode !== 0
        onActivated: Transform.gizmoMode = 0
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
        id: undoAction
        text: qsTr("&Undo")
        shortcut: StandardKey.Undo
        enabled: Scene.canUndo
        onTriggered: Scene.undo()
    }
    Action {
        id: redoAction
        text: qsTr("&Redo")
        shortcut: StandardKey.Redo
        enabled: Scene.canRedo
        onTriggered: Scene.redo()
    }
    Action {
        id: deleteAction
        text: qsTr("&Delete")
        shortcut: StandardKey.Delete
        enabled: Scene.selectionCount > 0
        onTriggered: Scene.removeSelected()
    }
    Action {
        id: duplicateAction
        text: qsTr("D&uplicate")
        shortcut: "Ctrl+D"
        enabled: Scene.selectionCount > 0
        onTriggered: Scene.duplicateSelected()
    }
    Action {
        id: selectAllAction
        text: qsTr("Select &All")
        shortcut: StandardKey.SelectAll
        enabled: Scene.count > 0
        onTriggered: Scene.selectAll()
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
            MenuItem { action: undoAction }
            MenuItem { action: redoAction }
            MenuSeparator {}
            MenuItem { action: deleteAction }
            MenuItem { action: duplicateAction }
            MenuItem { action: selectAllAction }
            MenuSeparator {}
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
            ButtonGroup { id: modeGroup }
            Repeater {
                model: [
                    { key: "transform", label: qsTr("Transform"), available: true },
                    { key: "supports", label: qsTr("Supports"), available: false },
                    { key: "slice", label: qsTr("Slice"), available: true }
                ]
                // Wrapper so the tooltip also works on disabled buttons.
                Item {
                    required property var modelData
                    implicitWidth: modeButton.implicitWidth
                    implicitHeight: modeButton.implicitHeight
                    ToolButton {
                        id: modeButton
                        objectName: "mode_" + parent.modelData.key
                        anchors.fill: parent
                        text: parent.modelData.label
                        checkable: true
                        enabled: parent.modelData.available
                        checked: window.mode === parent.modelData.key
                        ButtonGroup.group: modeGroup
                        font.bold: checked
                        onClicked: window.mode = parent.modelData.key
                    }
                    HoverHandler { id: modeHover }
                    ToolTip.visible: modeHover.hovered && !parent.modelData.available
                    ToolTip.text: qsTr("Not available yet")
                }
            }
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
            PrinterSelector {
                objectName: "printerSelector"
                onManageRequested: window.openPrinterManager()
            }
        }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Open model")
        nameFilters: [qsTr("STL files (*.stl *.STL)"), qsTr("All files (*)")]
        fileMode: FileDialog.OpenFiles
        onAccepted: Scene.addFiles(selectedFiles)
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        ScenePanel {
            Layout.fillWidth: false
            Layout.preferredWidth: 240
            Layout.minimumWidth: 240
            Layout.maximumWidth: 240
            Layout.fillHeight: true
        }

        Rectangle {
            Layout.fillHeight: true
            implicitWidth: 1
            color: palette.mid
        }

        Item {
            id: viewArea
            Layout.fillWidth: true
            Layout.fillHeight: true

            Viewport {
                id: viewport
                objectName: "viewport"
                gizmoEnabled: window.mode === "transform"
                anchors.fill: parent
                focus: true
                Keys.onEscapePressed: Scene.clearSelection()
            }
            Connections {
                target: Scene
                function onLoadFailed(message) { errorBanner.show(message) }
            }

            DropArea {
                anchors.fill: parent
                onEntered: drag => drag.accepted = drag.hasUrls
                onDropped: drop => {
                    if (drop.hasUrls)
                        Scene.addFiles(drop.urls)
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

            Column {
                anchors.top: parent.top
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.topMargin: 12
                width: parent.width
                spacing: 8

                ErrorBanner {
                    id: errorBanner
                    anchors.horizontalCenter: parent.horizontalCenter
                }

                InfoBanner {
                    objectName: "inchHint"
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: Scene.inchHintVisible
                    text: Scene.inchHintText
                    actionText: qsTr("Scale ×25.4")
                    onActionTriggered: Scene.acceptInchHint()
                    onDismissed: Scene.dismissInchHint()
                }
            }

            // Value of the running gizmo drag, next to the cursor.
            Label {
                objectName: "gizmoLabel"
                visible: viewport.gizmoLabel !== ""
                text: viewport.gizmoLabel
                x: viewport.x + viewport.gizmoLabelPos.x
                y: viewport.y + viewport.gizmoLabelPos.y
                padding: 4
                color: "#f0f0f0"
                background: Rectangle { color: "#d0202020"; radius: 3 }
            }

            // Orbit center marker (constant size, on top of the models).
            Rectangle {
                objectName: "pivotMarker"
                visible: viewport.pivotVisible
                width: 10
                height: 10
                radius: 5
                x: viewport.x + viewport.pivotPos.x - width / 2
                y: viewport.y + viewport.pivotPos.y - height / 2
                color: "#ffd54f"
                border.color: "#202020"
                border.width: 2
            }

            // Layer preview (Slice mode, after slicing): replaces the 3D view while active.
            Rectangle {
                anchors.fill: parent
                visible: window.mode === "slice" && Slicing.previewActive
                color: "#111316"
                clip: true // zoomed/panned layers must not draw over the side panels
                LayerPreview {
                    id: layerPreview
                    objectName: "layerPreview"
                    anchors.fill: parent
                    layerIndex: Slicing.currentLayer
                    focus: parent.visible
                    Keys.onUpPressed: Slicing.currentLayer = Slicing.currentLayer + 1
                    Keys.onDownPressed: Slicing.currentLayer = Slicing.currentLayer - 1
                    Keys.onPressed: event => {
                        if (event.key === Qt.Key_PageUp) { Slicing.currentLayer = Slicing.currentLayer + 10; event.accepted = true }
                        else if (event.key === Qt.Key_PageDown) { Slicing.currentLayer = Slicing.currentLayer - 10; event.accepted = true }
                    }
                }
                // Plate (screen) outline.
                Rectangle {
                    x: layerPreview.imageRect.x - 1
                    y: layerPreview.imageRect.y - 1
                    width: layerPreview.imageRect.width + 2
                    height: layerPreview.imageRect.height + 2
                    color: "transparent"
                    border.color: "#5a6a80"
                    border.width: 1
                }
                Label {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: 10
                    readonly property var info: { Slicing.currentLayer; Slicing.layerCount; return Slicing.layerInfo(Slicing.currentLayer) }
                    text: info.number ? qsTr("Layer %1 / %2   z = %3 mm   %4 mm²   (wheel: zoom, drag: pan, double-click: fit, ↑↓ PgUp PgDn: layers)")
                                            .arg(info.number).arg(Slicing.layerCount).arg(Number(info.heightMm).toFixed(3))
                                            .arg(Number(info.areaMm2).toFixed(1)) : ""
                    opacity: 0.75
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

        Rectangle {
            Layout.fillHeight: true
            implicitWidth: 1
            color: palette.mid
        }

        StackLayout {
            Layout.fillWidth: false
            Layout.preferredWidth: 340
            Layout.minimumWidth: 340
            Layout.maximumWidth: 340
            Layout.fillHeight: true
            currentIndex: ["transform", "supports", "slice"].indexOf(window.mode)

            TransformPanel {}
            Item {}
            SlicePanel {}
        }
    }

    function openPrinterManager() {
        if (!printerManagerLoader.active)
            printerManagerLoader.active = true
        printerManagerLoader.item.showAndRaise()
    }

    Loader {
        id: printerManagerLoader
        objectName: "printerManagerLoader"
        active: false
        sourceComponent: PrinterManager { transientParent: window }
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
}
