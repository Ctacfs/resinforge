import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import ResinTinker

// Printer profile manager: list on the left, the selected profile's fields on the right.
// Edits stay in the window until Save; built-in profiles are read-only (Duplicate to customize).
ApplicationWindow {
    id: root

    objectName: "printerManager"
    title: qsTr("Printers — ResinTinker")
    width: 820
    height: 640
    minimumWidth: 640
    minimumHeight: 480
    modality: Qt.NonModal

    property string selectedId: Printers.currentId
    property var loaded: ({})      // profile as stored
    property var draft: ({})       // edited copy (numbers as text)
    property var fieldErrors: ({})
    property string message: ""
    property bool messageIsError: false
    property var pendingAction: null   // run after "Discard"/"Save" in the unsaved-edits dialog
    property bool closingConfirmed: false

    readonly property bool builtin: loaded.builtin === true
    readonly property var editableKeys: ["name", "vendor", "model", "notes", "resolutionX", "resolutionY",
        "screenWidthMm", "screenDepthMm", "buildHeightMm", "mirrorX", "mirrorY", "portrait", "outputFormat",
        "unsupported"]
    readonly property bool dirty: {
        for (const k of editableKeys) {
            if (JSON.stringify(draft[k]) !== JSON.stringify(loaded[k]))
                return true
        }
        return false
    }

    function showAndRaise() {
        selectProfile(Printers.currentId, true)
        show()
        raise()
        requestActivate()
    }
    function load(id) {
        const p = Printers.profile(id)
        selectedId = id
        loaded = p
        const d = {}
        for (const k of editableKeys)
            d[k] = p[k]
        draft = d
        fieldErrors = {}
    }
    function setField(key, value) {
        const d = Object.assign({}, draft)
        d[key] = value
        draft = d
        if (fieldErrors[key] !== undefined) {
            const e = Object.assign({}, fieldErrors)
            delete e[key]
            fieldErrors = e
        }
    }
    function showMessage(text, isError) {
        message = text
        messageIsError = isError
    }
    // Runs `action` now, or after the user resolved unsaved edits.
    function guarded(action) {
        if (!dirty) {
            action()
            return
        }
        pendingAction = action
        unsavedDialog.open()
    }
    function selectProfile(id, force) {
        if (force) {
            load(id)
            return
        }
        guarded(() => load(id))
    }
    function save() {
        const r = Printers.save(selectedId, draft)
        if (r.ok) {
            load(selectedId)
            showMessage(qsTr("Saved."), false)
        } else {
            fieldErrors = r.fieldErrors
            showMessage(r.error, true)
        }
        return r.ok
    }
    function revert() {
        load(selectedId)
        message = ""
    }
    function afterCreate(r) {
        if (r.ok) {
            load(r.id)
            showMessage(qsTr("Created \"%1\".").arg(loaded.name), false)
        } else {
            showMessage(r.error, true)
        }
    }
    // Draft lengths are mm (as text while typed); shown in the display unit. Untyped on purpose (qmlcachegen).
    function shownLength(v) {
        if (v === undefined)
            return ""
        if (Preferences.lengthUnit === 0)
            return String(v)
        const n = Number(String(v).replace(",", "."))
        return isFinite(n) && String(v).trim() !== "" ? String(Number(Preferences.showLength(n).toFixed(4))) : String(v)
    }
    function storedLength(text) {
        if (Preferences.lengthUnit === 0)
            return text
        const n = Number(String(text).trim().replace(",", "."))
        return String(text).trim() !== "" && isFinite(n) ? String(Preferences.typedLength(n)) : text
    }
    function pixelSize(sizeKey, resKey) {
        const size = Number(String(draft[sizeKey]).replace(",", "."))
        const res = Number(draft[resKey])
        return (size > 0 && res > 0) ? (size * 1000 / res).toFixed(1) : "—"
    }

    onClosing: close => {
        if (dirty && !closingConfirmed) {
            close.accepted = false
            pendingAction = () => { closingConfirmed = true; root.close() }
            unsavedDialog.open()
            return
        }
        closingConfirmed = false
        message = ""
    }

    Shortcut {
        sequences: [StandardKey.Close]
        onActivated: root.close()
    }
    Shortcut {
        sequences: [StandardKey.Save]
        enabled: root.dirty && !root.builtin
        onActivated: root.save()
    }

    MessageDialog {
        id: unsavedDialog
        title: qsTr("Unsaved changes")
        text: qsTr("The profile \"%1\" has unsaved changes.").arg(root.loaded.name || "")
        buttons: MessageDialog.Save | MessageDialog.Discard | MessageDialog.Cancel
        onButtonClicked: (button, role) => {
            const action = root.pendingAction
            root.pendingAction = null
            if (button === MessageDialog.Save) {
                if (root.save() && action)
                    action()
            } else if (button === MessageDialog.Discard) {
                root.revert()
                if (action)
                    action()
            }
        }
    }
    MessageDialog {
        id: deleteDialog
        title: qsTr("Delete printer profile")
        text: qsTr("Delete \"%1\"? The profile file is removed.").arg(root.loaded.name || "")
        buttons: MessageDialog.Yes | MessageDialog.No
        onButtonClicked: (button, role) => {
            if (button !== MessageDialog.Yes)
                return
            const r = Printers.remove(root.selectedId)
            if (r.ok) {
                root.load(Printers.currentId)
                root.showMessage(qsTr("Deleted."), false)
            } else {
                root.showMessage(r.error, true)
            }
        }
    }
    MessageDialog {
        id: reportDialog
        title: qsTr("PrusaSlicer import")
    }
    FileDialog {
        id: importDialog
        title: qsTr("Import PrusaSlicer printer profile")
        nameFilters: [qsTr("PrusaSlicer configuration (*.ini)"), qsTr("All files (*)")]
        fileMode: FileDialog.OpenFile
        onAccepted: {
            const r = Printers.importPrusa(selectedFile)
            if (r.ok) {
                root.load(r.ids[0])
                root.showMessage(qsTr("Imported %n profile(s).", "", r.ids.length), false)
            } else {
                root.showMessage(r.error, true)
            }
            reportDialog.text = r.ok ? r.report : r.error
            reportDialog.open()
        }
    }
    FileDialog {
        id: exportDialog
        title: qsTr("Export as PrusaSlicer printer profile")
        nameFilters: [qsTr("PrusaSlicer configuration (*.ini)")]
        fileMode: FileDialog.SaveFile
        defaultSuffix: "ini"
        onAccepted: {
            const r = Printers.exportPrusa(root.selectedId, selectedFile)
            root.showMessage(r.ok ? qsTr("Exported.") : r.error, !r.ok)
        }
    }

    footer: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.margins: 4
            Label {
                Layout.fillWidth: true
                text: root.message
                color: root.messageIsError ? "#ff8a80" : palette.windowText
                elide: Text.ElideRight
                ToolTip.visible: msgHover.hovered && truncated
                ToolTip.text: root.message
                HoverHandler { id: msgHover }
            }
            Button {
                objectName: "useButton"
                text: Printers.currentId === root.selectedId ? qsTr("Current printer") : qsTr("Use this printer")
                enabled: Printers.currentId !== root.selectedId
                onClicked: root.guarded(() => Printers.select(root.selectedId))
            }
            Button {
                objectName: "revertButton"
                text: qsTr("Revert")
                enabled: root.dirty
                onClicked: root.revert()
            }
            Button {
                objectName: "saveButton"
                text: qsTr("Save")
                highlighted: true
                enabled: root.dirty && !root.builtin
                onClicked: root.save()
            }
            Button {
                text: qsTr("Close")
                onClicked: root.close()
            }
        }
    }

    // The profile list and the editor; the list's width is changed by dragging the handle between them.
    SplitView {
        objectName: "printerSplit"
        anchors.fill: parent
        anchors.margins: 8
        orientation: Qt.Horizontal

        ColumnLayout {
            objectName: "printerListPane"
            SplitView.preferredWidth: 250
            SplitView.minimumWidth: 160
            SplitView.maximumWidth: 600
            ListView {
                id: list
                objectName: "printerList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: Printers.profiles
                delegate: ItemDelegate {
                    required property var modelData
                    width: ListView.view.width
                    highlighted: modelData.id === root.selectedId
                    text: modelData.name
                    font.bold: modelData.id === Printers.currentId
                    contentItem: RowLayout {
                        Label {
                            Layout.fillWidth: true
                            text: modelData.name
                            font: parent.parent.font
                            elide: Text.ElideRight
                        }
                        Label {
                            text: modelData.builtin
                                  ? (modelData.experimental ? qsTr("built-in, experimental") : qsTr("built-in"))
                                  : ""
                            opacity: 0.55
                            font.pixelSize: 11
                        }
                    }
                    onClicked: root.selectProfile(modelData.id, false)
                }
                ScrollBar.vertical: ScrollBar {}
            }
            GridLayout {
                Layout.fillWidth: true
                columns: 3
                Button {
                    text: qsTr("New")
                    Layout.fillWidth: true
                    onClicked: root.guarded(() => root.afterCreate(Printers.createNew()))
                }
                Button {
                    objectName: "duplicateButton"
                    text: qsTr("Duplicate")
                    Layout.fillWidth: true
                    onClicked: root.guarded(() => root.afterCreate(Printers.duplicate(root.selectedId)))
                }
                Button {
                    text: qsTr("Delete")
                    Layout.fillWidth: true
                    enabled: !root.builtin
                    onClicked: deleteDialog.open()
                }
                Button {
                    text: qsTr("Import PrusaSlicer…")
                    Layout.columnSpan: 3
                    Layout.fillWidth: true
                    onClicked: root.guarded(() => importDialog.open())
                }
                Button {
                    text: qsTr("Export PrusaSlicer…")
                    Layout.columnSpan: 3
                    Layout.fillWidth: true
                    onClicked: {
                        exportDialog.selectedFile = "file:///" + (root.loaded.name || "printer").replace(/[\\/:*?"<>|]/g, "_") + ".ini"
                        exportDialog.open()
                    }
                }
            }
            Label {
                Layout.fillWidth: true
                visible: Printers.warnings.length > 0
                text: qsTr("Skipped files:\n%1").arg(Printers.warnings.join("\n"))
                color: "#ffb74d"
                wrapMode: Text.Wrap
                font.pixelSize: 11
            }
        }

        ScrollView {
            SplitView.fillWidth: true
            SplitView.minimumWidth: 320
            leftPadding: 8
            contentWidth: availableWidth

            ColumnLayout {
                width: parent.width
                spacing: 6

                Label {
                    Layout.fillWidth: true
                    visible: root.builtin
                    text: qsTr("Built-in profile (read-only). Duplicate it to make your own version.")
                    wrapMode: Text.Wrap
                    opacity: 0.8
                }
                Label {
                    objectName: "experimentalNote"
                    Layout.fillWidth: true
                    visible: root.loaded.experimental === true
                    text: qsTr("Experimental: files for this printer are checked against UVtools but not yet "
                               + "tested on the printer itself.")
                    wrapMode: Text.Wrap
                    color: "#ffb74d"
                }

                component FieldLabel: Label { Layout.alignment: Qt.AlignRight | Qt.AlignVCenter; opacity: 0.85 }
                component ErrorText: Label {
                    property string key
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    visible: root.fieldErrors[key] !== undefined
                    text: root.fieldErrors[key] || ""
                    color: "#ff8a80"
                    font.pixelSize: 11
                }
                component TextInput: TextField {
                    property string key
                    // A length kept in mm in the draft, shown and typed in the Preferences length unit.
                    property bool lengthField: false
                    property string typed: ""
                    Layout.fillWidth: true
                    objectName: "field_" + key
                    enabled: !root.builtin
                    text: lengthField ? (activeFocus && typed !== "" ? typed : root.shownLength(root.draft[key]))
                                      : (root.draft[key] === undefined ? "" : String(root.draft[key]))
                    onTextEdited: {
                        if (lengthField) {
                            typed = text
                            root.setField(key, root.storedLength(text))
                        } else {
                            root.setField(key, text)
                        }
                    }
                    onActiveFocusChanged: if (!activeFocus) typed = ""
                    color: root.fieldErrors[key] !== undefined ? "#ff8a80" : palette.text
                }

                GroupBox {
                    title: qsTr("General")
                    Layout.fillWidth: true
                    GridLayout {
                        anchors.fill: parent
                        columns: 2
                        FieldLabel { text: qsTr("Name") }
                        TextInput { key: "name" }
                        ErrorText { key: "name" }
                        FieldLabel { text: qsTr("Vendor") }
                        TextInput { key: "vendor" }
                        FieldLabel { text: qsTr("Model") }
                        TextInput { key: "model" }
                    }
                }

                GroupBox {
                    title: qsTr("Screen and plate")
                    Layout.fillWidth: true
                    GridLayout {
                        anchors.fill: parent
                        columns: 2
                        FieldLabel { text: qsTr("Resolution X (px)") }
                        TextInput { key: "resolutionX"; inputMethodHints: Qt.ImhDigitsOnly }
                        ErrorText { key: "resolutionX" }
                        FieldLabel { text: qsTr("Resolution Y (px)") }
                        TextInput { key: "resolutionY"; inputMethodHints: Qt.ImhDigitsOnly }
                        ErrorText { key: "resolutionY" }
                        FieldLabel { text: qsTr("Screen width X (%1)").arg(Preferences.lengthLabel) }
                        TextInput { key: "screenWidthMm"; lengthField: true }
                        ErrorText { key: "screenWidthMm" }
                        FieldLabel { text: qsTr("Screen depth Y (%1)").arg(Preferences.lengthLabel) }
                        TextInput { key: "screenDepthMm"; lengthField: true }
                        ErrorText { key: "screenDepthMm" }
                        FieldLabel { text: qsTr("Pixel size") }
                        Label {
                            objectName: "pixelSize"
                            text: qsTr("%1 × %2 µm").arg(root.pixelSize("screenWidthMm", "resolutionX"))
                                                     .arg(root.pixelSize("screenDepthMm", "resolutionY"))
                        }
                        FieldLabel { text: qsTr("Build height (%1)").arg(Preferences.lengthLabel) }
                        TextInput { key: "buildHeightMm"; lengthField: true }
                        ErrorText { key: "buildHeightMm" }
                    }
                }

                GroupBox {
                    title: qsTr("Output")
                    Layout.fillWidth: true
                    GridLayout {
                        anchors.fill: parent
                        columns: 2
                        FieldLabel { text: qsTr("File format") }
                        ComboBox {
                            objectName: "formatCombo"
                            Layout.fillWidth: true
                            enabled: !root.builtin
                            textRole: "label"
                            valueRole: "id"
                            model: {
                                const f = Printers.formatInfos.slice()
                                if (root.draft.outputFormat && !f.some(i => i.id === root.draft.outputFormat))
                                    f.push({ id: root.draft.outputFormat,
                                             label: qsTr("%1 — not supported yet").arg(root.draft.outputFormat),
                                             versions: [], defaultVersion: 0 })
                                return f
                            }
                            currentIndex: Math.max(0, model.findIndex(i => i.id === root.draft.outputFormat))
                            onActivated: index => {
                                root.setField("outputFormat", model[index].id)
                                root.setField("formatVersion", 0) // the new format's default
                            }
                        }
                        FieldLabel { text: qsTr("File version") }
                        ComboBox {
                            id: versionCombo
                            objectName: "versionCombo"
                            Layout.fillWidth: true
                            readonly property var info:
                                Printers.formatInfos.find(i => i.id === root.draft.outputFormat)
                            enabled: !root.builtin && info !== undefined && info.versions.length > 1
                            textRole: "label"
                            valueRole: "value"
                            model: {
                                if (!info)
                                    return [{ label: qsTr("—"), value: 0 }]
                                const m = [{ label: qsTr("Default (%1)").arg(info.defaultVersion), value: 0 }]
                                for (const v of info.versions)
                                    m.push({ label: String(v), value: v })
                                const cur = root.draft.formatVersion || 0
                                if (cur && info.versions.indexOf(cur) < 0)
                                    m.push({ label: qsTr("%1 (not supported)").arg(cur), value: cur })
                                return m
                            }
                            currentIndex: Math.max(0, model.findIndex(i => i.value === (root.draft.formatVersion || 0)))
                            onActivated: index => root.setField("formatVersion", model[index].value)
                        }
                        ErrorText { key: "formatVersion" }
                        FieldLabel { text: qsTr("Image orientation") }
                        ComboBox {
                            Layout.fillWidth: true
                            enabled: !root.builtin
                            model: [qsTr("Landscape"), qsTr("Portrait (image rotated 90°)")]
                            currentIndex: root.draft.portrait ? 1 : 0
                            onActivated: index => root.setField("portrait", index === 1)
                        }
                        FieldLabel { text: qsTr("Mirror image") }
                        RowLayout {
                            CheckBox {
                                text: qsTr("X")
                                enabled: !root.builtin
                                checked: root.draft.mirrorX === true
                                onToggled: root.setField("mirrorX", checked)
                            }
                            CheckBox {
                                text: qsTr("Y")
                                enabled: !root.builtin
                                checked: root.draft.mirrorY === true
                                onToggled: root.setField("mirrorY", checked)
                            }
                        }
                    }
                }

                GroupBox {
                    objectName: "unsupportedOptions"
                    title: qsTr("Unsupported resin options")
                    Layout.fillWidth: true
                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Ticked options are shown disabled in the Slice panel: the machine or its file format cannot use them.")
                            wrapMode: Text.Wrap
                            opacity: 0.7
                            font.pixelSize: 12
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Repeater {
                                model: Printers.resinOptions
                                delegate: RowLayout {
                                    id: optRow
                                    required property var modelData
                                    readonly property var map: root.draft.unsupported || ({})
                                    readonly property bool ticked: map[modelData.key] !== undefined
                                    Layout.fillWidth: true
                                    // Options sorted by key, so the dirty check compares like with like.
                                    function store(m) {
                                        const sorted = {}
                                        for (const k of Object.keys(m).sort())
                                            sorted[k] = m[k]
                                        root.setField("unsupported", sorted)
                                    }
                                    CheckBox {
                                        objectName: "unsupported_" + optRow.modelData.key
                                        text: optRow.modelData.label
                                        enabled: !root.builtin
                                        checked: optRow.ticked
                                        Layout.preferredWidth: 300
                                        onToggled: {
                                            const m = Object.assign({}, optRow.map)
                                            if (checked)
                                                m[optRow.modelData.key] = optRow.modelData.suggested || ""
                                            else
                                                delete m[optRow.modelData.key]
                                            optRow.store(m)
                                        }
                                    }
                                    Label {
                                        visible: optRow.ticked
                                        text: qsTr("uses instead")
                                        opacity: 0.7
                                    }
                                    ComboBox {
                                        objectName: "replacement_" + optRow.modelData.key
                                        visible: optRow.ticked
                                        enabled: !root.builtin
                                        Layout.fillWidth: true
                                        readonly property var keys: [""].concat(Printers.resinOptions
                                            .map(o => o.key).filter(k => k !== optRow.modelData.key))
                                        model: keys.map(k => k === "" ? qsTr("nothing")
                                            : Printers.resinOptions.find(o => o.key === k).label)
                                        currentIndex: Math.max(0, keys.indexOf(optRow.map[optRow.modelData.key] || ""))
                                        onActivated: index => {
                                            const m = Object.assign({}, optRow.map)
                                            m[optRow.modelData.key] = keys[index]
                                            optRow.store(m)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                GroupBox {
                    title: qsTr("Notes")
                    Layout.fillWidth: true
                    TextArea {
                        anchors.fill: parent
                        implicitHeight: 80
                        enabled: !root.builtin
                        wrapMode: TextEdit.Wrap
                        text: root.draft.notes === undefined ? "" : root.draft.notes
                        onTextChanged: if (activeFocus) root.setField("notes", text)
                    }
                }
            }
        }
    }
}
