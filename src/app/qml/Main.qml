import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import ResinTinker

ApplicationWindow {
    id: window

    property url initialFile
    property bool openPreferencesOnStart: false
    property bool showHomeOnStart: false
    // The Home screen covers the workspace (viewport and side panels stay alive underneath).
    property bool homeVisible: false
    // Active workspace mode: "transform", "hollow", "supports" or "slice".
    // Set by main(): version, qtVersion, source, notices (Help → About).
    property var appInfo: ({})
    property string mode: "transform"
    Binding { target: Supports; property: "active"; value: window.mode === "supports" && !window.homeVisible }
    Binding { target: Hollow; property: "active"; value: window.mode === "hollow" && !window.homeVisible }
    // Choosing a mode (button or shortcut) leaves the Home screen.
    function showMode(m) {
        window.mode = m
        window.homeVisible = false
    }

    width: 1400
    height: 900
    visible: true
    title: Project.displayName + (Project.modified ? " •" : "") + " — ResinTinker " + (appInfo.version || "")

    // Set once the user chose to close despite unsaved changes (or saved them).
    property bool forceClose: false
    // Runs after the unsaved-changes question was answered with Save (once saved) or Discard.
    property var pendingAction: null

    Component.onCompleted: {
        Project.viewport = viewport
        if (initialFile.toString() !== "")
            openFiles([initialFile])
        if (openPreferencesOnStart)
            preferencesAction.trigger()
        // A crash-recovery offer is shown in the workspace, so it wins over Home.
        homeVisible = showHomeOnStart && initialFile.toString() === "" && !Project.recoveryAvailable
    }

    onClosing: close => {
        if (Project.modified && !forceClose) {
            close.accepted = false
            confirmUnsaved(() => { window.forceClose = true; window.close() })
        }
    }

    // Models are added to the plate; a project file replaces the scene (after asking about changes).
    function openFiles(urls) {
        if (homeVisible && urls.length > 0)
            showMode("transform")
        const models = []
        let projectUrl = null
        for (let i = 0; i < urls.length; ++i) {
            if (Project.isProjectFile(urls[i])) {
                if (projectUrl === null)
                    projectUrl = urls[i]
            } else {
                models.push(urls[i])
            }
        }
        if (models.length > 0)
            Scene.addFiles(models)
        if (projectUrl !== null)
            confirmUnsaved(() => Project.open(projectUrl))
    }

    function confirmUnsaved(action) {
        if (!Project.modified) {
            action()
            return
        }
        pendingAction = action
        unsavedDialog.open()
    }

    function saveThen(action) {
        pendingAction = action
        if (!Project.save())
            saveProjectDialog.open()
    }

    // Workspace modes: Ctrl+1…4 (Cmd on macOS); shown in the mode buttons' tooltips.
    readonly property var modeKeys: ["transform", "hollow", "supports", "slice"]
    readonly property string modeTitle: ({ "transform": qsTr("Transform"), "hollow": qsTr("Hollow"),
                                           "supports": qsTr("Supports"), "slice": qsTr("Slice") })[mode]
    // Side panels: Ctrl+[ the mode panel (left), Ctrl+] the common panel (right).
    Shortcut {
        sequence: "Ctrl+["
        context: Qt.ApplicationShortcut
        onActivated: Preferences.leftPanelCollapsed = !Preferences.leftPanelCollapsed
    }
    Shortcut {
        sequence: "Ctrl+]"
        context: Qt.ApplicationShortcut
        onActivated: Preferences.rightPanelCollapsed = !Preferences.rightPanelCollapsed
    }
    Shortcut {
        sequence: "Ctrl+1"
        context: Qt.ApplicationShortcut
        onActivated: window.showMode("transform")
    }
    Shortcut {
        sequence: "Ctrl+2"
        context: Qt.ApplicationShortcut
        onActivated: window.showMode("hollow")
    }
    Shortcut {
        sequence: "Ctrl+3"
        context: Qt.ApplicationShortcut
        onActivated: window.showMode("supports")
    }
    Shortcut {
        sequence: "Ctrl+4"
        context: Qt.ApplicationShortcut
        onActivated: window.showMode("slice")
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
        id: newAction
        text: qsTr("&New project")
        shortcut: StandardKey.New
        enabled: !Project.busy
        onTriggered: window.confirmUnsaved(() => Project.newProject())
    }
    Action {
        id: openAction
        text: qsTr("&Open…")
        shortcut: StandardKey.Open
        onTriggered: fileDialog.open()
    }
    Action {
        id: saveAction
        text: qsTr("&Save")
        shortcut: "Ctrl+S"
        enabled: !Project.busy
        onTriggered: window.saveThen(null)
    }
    Action {
        id: saveAsAction
        text: qsTr("Save &As…")
        shortcut: "Ctrl+Shift+S"
        enabled: !Project.busy
        onTriggered: { window.pendingAction = null; saveProjectDialog.open() }
    }
    Action {
        id: bundleAction
        text: qsTr("Save As &Bundle…")
        enabled: !Project.busy && Scene.count > 0
        onTriggered: bundleDialog.open()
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
        objectName: "overlayAction"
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
        // In the Supports / Hollow modes Delete removes the selected supports / drain holes, not the models.
        enabled: window.mode === "supports" ? Supports.selectedCount > 0
                 : window.mode === "hollow" ? Hollow.selectedCount > 0 || Hollow.channelSelected
                 : Scene.selectionCount > 0
        onTriggered: window.mode === "supports" ? Supports.deleteSelected()
                     : window.mode === "hollow" ? Hollow.deleteSelected() : Scene.removeSelected()
    }
    Shortcut {
        // Blender-style X for the models, only in the Transform mode (no accidental model removal elsewhere;
        // the Supports / Hollow panels use X for supports / drain holes).
        objectName: "deleteModelsShortcut"
        sequence: "X"
        enabled: window.mode === "transform" && Scene.selectionCount > 0
        onActivated: Scene.removeSelected()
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
        onTriggered: window.close()
    }

    menuBar: MenuBar {
        Menu {
            title: qsTr("&File")
            MenuItem { action: newAction }
            MenuItem { action: openAction }
            Menu {
                id: recentMenu
                title: qsTr("Open &Recent")
                enabled: Project.recentProjects.length > 0
                Instantiator {
                    model: Project.recentProjects
                    delegate: MenuItem {
                        required property string modelData
                        text: modelData.split("/").pop()
                        onTriggered: window.confirmUnsaved(() => Project.open("file://" + modelData))
                    }
                    onObjectAdded: (index, object) => recentMenu.insertItem(index, object)
                    onObjectRemoved: (index, object) => recentMenu.removeItem(object)
                }
            }
            MenuSeparator {}
            MenuItem { action: saveAction }
            MenuItem { action: saveAsAction }
            MenuItem { action: bundleAction }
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
        Menu {
            title: qsTr("&Help")
            MenuItem {
                objectName: "aboutMenuItem"
                text: qsTr("&About ResinTinker")
                onTriggered: aboutDialog.open()
            }
        }
    }

    AboutDialog {
        id: aboutDialog
        info: window.appInfo
    }

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 6
            anchors.rightMargin: 10
            spacing: 2
            ToolButton {
                objectName: "homeButton"
                text: qsTr("Home")
                checkable: true
                checked: window.homeVisible
                font.bold: checked
                onClicked: window.homeVisible = true
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("Recent projects and models")
            }
            ToolSeparator {}
            Repeater {
                model: [
                    { key: "transform", label: qsTr("Transform"), available: true },
                    { key: "hollow", label: qsTr("Hollow"), available: true },
                    { key: "supports", label: qsTr("Supports"), available: true },
                    { key: "slice", label: qsTr("Slice"), available: true }
                ]
                // Wrapper so the tooltip also works on disabled buttons.
                Item {
                    id: modeItem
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
                        checked: window.mode === parent.modelData.key && !window.homeVisible
                        font.bold: checked
                        onClicked: window.showMode(parent.modelData.key)
                    }
                    HoverHandler { id: modeHover }
                    ToolTip.visible: modeHover.hovered
                    ToolTip.delay: 500
                    ToolTip.text: modeItem.modelData.available
                                  ? qsTr("%1 (%2)").arg(modeItem.modelData.label)
                                        .arg((Qt.platform.os === "osx" ? "⌘" : "Ctrl+")
                                             + (window.modeKeys.indexOf(modeItem.modelData.key) + 1))
                                  : qsTr("Not available yet")
                }
            }
            Item { Layout.fillWidth: true }
            ToolSeparator {}
            PrinterSelector {
                objectName: "printerSelector"
                onManageRequested: window.openPrinterManager()
            }
        }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Open model or project")
        nameFilters: [qsTr("Models and projects (*.stl *.STL *.rtproj *.rfproj)"), qsTr("STL files (*.stl *.STL)"),
                      qsTr("ResinTinker projects (*.rtproj *.rfproj)"), qsTr("All files (*)")]
        fileMode: FileDialog.OpenFiles
        onAccepted: window.openFiles(selectedFiles)
    }
    FileDialog {
        id: saveProjectDialog
        title: qsTr("Save project")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("ResinTinker projects (*.rtproj)")]
        defaultSuffix: "rtproj"
        onAccepted: Project.saveAs(selectedFile)
        onRejected: window.pendingAction = null
        onVisibleChanged: if (visible) selectedFile = "file:///" + Project.suggestedFileName()
    }
    FileDialog {
        id: bundleDialog
        title: qsTr("Save self-contained bundle")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("ResinTinker projects (*.rtproj)")]
        defaultSuffix: "rtproj"
        onAccepted: Project.saveBundle(selectedFile)
        onVisibleChanged: if (visible) selectedFile = "file:///" + Project.displayName + "-bundle.rtproj"
    }
    Connections {
        target: Project
        function onSaved(ok) {
            const action = window.pendingAction
            window.pendingAction = null
            if (ok && action)
                action()
        }
    }

    Dialog {
        id: unsavedDialog
        objectName: "unsavedDialog"
        anchors.centerIn: parent
        width: 420
        modal: true
        title: qsTr("Unsaved changes")
        Label {
            text: qsTr("Save the changes to %1?").arg(Project.displayName)
        }
        footer: DialogButtonBox {
            Button {
                text: qsTr("Save")
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            Button {
                text: qsTr("Discard")
                DialogButtonBox.buttonRole: DialogButtonBox.DestructiveRole
            }
            Button {
                text: qsTr("Cancel")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            onAccepted: { unsavedDialog.close(); window.saveThen(window.pendingAction) }
            onRejected: { unsavedDialog.close(); window.pendingAction = null }
            onClicked: button => {
                if (button.DialogButtonBox.buttonRole === DialogButtonBox.DestructiveRole) {
                    unsavedDialog.close()
                    const action = window.pendingAction
                    window.pendingAction = null
                    if (action)
                        action()
                }
            }
        }
    }

    Dialog {
        id: profileDialog
        objectName: "profileWarningDialog"
        anchors.centerIn: parent
        width: Math.min(560, window.width - 80)
        modal: true
        visible: Project.profileWarnings.length > 0
        closePolicy: Popup.NoAutoClose
        title: qsTr("Print settings differ from the project")
        ColumnLayout {
            width: profileDialog.availableWidth
            spacing: 10
            Repeater {
                model: Project.profileWarnings
                delegate: ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        font.bold: true
                        text: modelData.missing
                              ? (modelData.kind === "printer" ? qsTr("Printer \"%1\" is not installed here.") : qsTr("Resin \"%1\" is not installed here.")).arg(modelData.name)
                              : (modelData.kind === "printer" ? qsTr("Printer \"%1\" changed since the project was saved:") : qsTr("Resin \"%1\" changed since the project was saved:")).arg(modelData.name)
                    }
                    Repeater {
                        model: modelData.diffs
                        delegate: Label {
                            required property var modelData
                            Layout.fillWidth: true
                            text: qsTr("%1: project %2, yours %3").arg(modelData.field).arg(modelData.project).arg(modelData.local)
                        }
                    }
                }
            }
        }
        footer: DialogButtonBox {
            Button {
                objectName: "useProjectValues"
                text: qsTr("Use project values")
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            Button {
                text: qsTr("Keep my profiles")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            onAccepted: Project.useProjectProfiles()
            onRejected: Project.keepLocalProfiles()
        }
    }

    HomeScreen {
        objectName: "homeScreen"
        anchors.fill: parent
        visible: window.homeVisible
        canGoBack: Scene.count > 0
        onBackRequested: window.homeVisible = false
        onNewProjectRequested: window.confirmUnsaved(() => { Project.newProject(); window.showMode("transform") })
        onOpenRequested: fileDialog.open()
        onProjectRequested: url => window.confirmUnsaved(() => { Project.open(url); window.showMode("transform") })
        onModelRequested: url => { Scene.addFile(url); window.showMode("transform") }
        onPrintersRequested: window.openPrinterManager()
        onPreferencesRequested: preferencesAction.trigger()
        onAboutRequested: aboutDialog.open()
        onFilesDropped: urls => window.openFiles(urls)
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        visible: !window.homeVisible

        SidePanel {
            objectName: "modePanelSide"
            title: window.modeTitle
            onLeft: true
            panelWidth: 340
            collapsed: Preferences.leftPanelCollapsed
            onToggleRequested: Preferences.leftPanelCollapsed = !Preferences.leftPanelCollapsed
            StackLayout {
                anchors.fill: parent
                currentIndex: ["transform", "hollow", "supports", "slice"].indexOf(window.mode)

                TransformPanel {}
                HollowPanel {}
                SupportPanel {}
                SlicePanel {
                    // A click on a check's warning: the mode where it is fixed, then point at the problem.
                    onGoToCheck: id => {
                        const m = Slicing.checkMode(id)
                        if (m !== "")
                            window.mode = m
                        Slicing.goToCheck(id)
                    }
                }
            }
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
                        window.openFiles(drop.urls)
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
                    objectName: "recoveryBanner"
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: Project.recoveryAvailable
                    text: qsTr("ResinTinker did not close normally. Restore the unsaved work (%1)?").arg(Project.recoveryInfo)
                    actionText: qsTr("Restore")
                    onActionTriggered: window.confirmUnsaved(() => Project.restoreRecovery())
                    onDismissed: Project.discardRecovery()
                }

                InfoBanner {
                    objectName: "projectMessage"
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: Project.message !== ""
                    color: Project.messageError ? "#5a3a2a" : "#2e4a6b"
                    border.color: Project.messageError ? "#a0704a" : "#4a72a0"
                    text: Project.message
                    actionText: qsTr("OK")
                    onActionTriggered: Project.clearMessage()
                    onDismissed: Project.clearMessage()
                }

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: Project.busy
                    width: 360
                    height: busyRow.implicitHeight + 16
                    radius: 6
                    color: "#2e4a6b"
                    RowLayout {
                        id: busyRow
                        anchors.fill: parent
                        anchors.margins: 8
                        Label { text: Project.busyText; color: "#e8f1ff" }
                        ProgressBar { Layout.fillWidth: true; value: Project.progress }
                        Button { text: qsTr("Cancel"); onClicked: Project.cancel() }
                    }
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
                HoverHandler {
                    id: previewHover
                }
                LayerRulers {
                    objectName: "layerRulers"
                    anchors.fill: parent
                    z: 1
                    preview: layerPreview
                    cursor: previewHover.hovered ? previewHover.point.position : null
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
                    anchors.leftMargin: 44 // right of the left ruler
                    objectName: "previewInfo"
                    readonly property var info: { Slicing.currentLayer; Slicing.layerCount; Slicing.stats; Preferences.lengthUnit; return Slicing.layerInfo(Slicing.currentLayer) }
                    width: parent.width - 44 - 120 // left ruler, layer slider
                    elide: Text.ElideRight
                    text: info.number ? qsTr("Layer %1 / %2   z = %3   %4   %5   (wheel: zoom, drag: pan, double-click: fit, ↑↓ PgUp PgDn: layers)")
                                            .arg(info.number).arg(Slicing.layerCount)
                                            .arg(Preferences.formatLength(Number(info.heightMm), 3))
                                            .arg(Preferences.formatArea(Number(info.areaMm2), 1)).arg(info.elapsedText) : ""
                    opacity: 0.75
                }
            }

            // View cube and layer range slider on the right edge of the 3D view, next to the common panel (hidden
            // while the layer preview replaces it).
            ViewCube {
                id: viewCube
                objectName: "viewCube"
                viewport: viewport
                visible: !(window.mode === "slice" && Slicing.previewActive)
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 8
            }
            LayerRangeSlider {
                objectName: "layerRange"
                viewport: viewport
                visible: viewport.hasModel && !(window.mode === "slice" && Slicing.previewActive)
                anchors.right: parent.right
                anchors.top: viewCube.bottom
                anchors.bottom: parent.bottom
                anchors.rightMargin: 14
                anchors.topMargin: 12
                anchors.bottomMargin: 60
            }
            // The same place in the layer preview: one handle over the sliced layers, with the time to the layer.
            LayerRangeSlider {
                objectName: "previewLayerRange"
                z: 2 // over the preview
                single: true
                viewport: viewport
                visible: window.mode === "slice" && Slicing.previewActive && Slicing.layerCount > 0
                singleCount: Slicing.layerCount
                singleValue: Slicing.currentLayer
                singleLabel: {
                    Slicing.stats
                    Preferences.lengthUnit // the label is in the display unit
                    const info = Slicing.layerInfo(Slicing.currentLayer)
                    return info.number ? qsTr("%1\n%2\n%3").arg(info.number)
                                                     .arg(Preferences.formatLength(Number(info.heightMm), 2))
                                                     .arg(info.elapsedText) : ""
                }
                onSingleMoved: layer => Slicing.currentLayer = layer
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.rightMargin: 14
                anchors.topMargin: 112
                anchors.bottomMargin: 60
                implicitWidth: 200
            }
            // Automatic slicing while the Slice mode is shown.
            Binding {
                target: Slicing
                property: "autoSlice"
                value: window.mode === "slice"
            }
            Binding {
                target: viewport
                property: "layerHeight"
                value: Resins.values["layerHeightMm"] === undefined ? 0.05 : Resins.values["layerHeightMm"]
            }
            // Section under the cursor: area, layer, height next to the cursor.
            Label {
                objectName: "sectionLabel"
                visible: viewport.sectionVisible
                text: viewport.sectionText
                x: viewport.x + viewport.sectionPos.x + 16
                y: viewport.y + viewport.sectionPos.y + 14
                padding: 4
                color: "#ffe08a"
                background: Rectangle { color: "#d0202020"; radius: 3 }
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
        SidePanel {
            objectName: "scenePanelSide"
            title: qsTr("Scene")
            onLeft: false
            panelWidth: 240
            collapsed: Preferences.rightPanelCollapsed
            onToggleRequested: Preferences.rightPanelCollapsed = !Preferences.rightPanelCollapsed
            ScenePanel {
                anchors.fill: parent
                viewport: viewport
                fitAction: fitAction
                resetAction: resetAction
            }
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
