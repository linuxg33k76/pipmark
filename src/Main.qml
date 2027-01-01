import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1180
    height: 760
    minimumWidth: 720
    minimumHeight: 460
    visible: true
    title: (backend.modified ? "* " : "") + backend.fileName + " — PipMark"
    color: p.bezelBg

    readonly property var p: backend.palette
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property string monoFont: "JetBrainsMono Nerd Font, Liberation Mono, Adwaita Mono, monospace"

    Material.theme: p.light ? Material.Light : Material.Dark
    Material.accent: p.fg
    Material.background: p.screenBg
    Material.foreground: p.fg

    // Split divider ratio (0.25 .. 0.75), loaded once from backend on startup
    // to avoid binding loops when persisting updates.
    property real splitRatio: 0.5
    // Left navigation drawer width (180 .. 420), loaded once on startup.
    property int leftNavWidth: 248
    // Guards proportional scroll sync so editor and preview never loop.
    property bool syncingScroll: false
    // Tracks pending destructive action behind the unsaved-changes dialog.
    property string pendingAction: ""
    property bool loadingEditorText: false
    property bool syncingPreview: false
    property string activePane: "edit"
    property bool findOpen: false
    property bool replaceOpen: false
    property bool findCaseSensitive: false
    property bool proofPanelOpen: false
    // Only auto-scroll to keep the cursor visible after edits or explicit
    // cursor moves, never after manual mouse-wheel scrolling.
    property bool pendingScrollToCursor: false
    property int lastCursorPos: 0
    property int lastTextLen: 0
    property bool previewPendingScrollToCursor: false
    property int previewLastCursorPos: 0
    property int previewLastTextLen: 0
    signal cursorClickReset()
    signal previewCursorClickReset()

    function syncEditorFromBackend() {
        loadingEditorText = true
        editor.text = backend.text
        editor.cursorPosition = 0
        editorFlick.contentY = 0
        previewFlick.contentY = 0
        pendingScrollToCursor = false
        lastCursorPos = 0
        lastTextLen = editor.text.length
        loadingEditorText = false
        updateCursorStats()
    }

    function syncEditorFromPreviewEdit() {
        loadingEditorText = true
        const savedPos = editor.cursorPosition
        const savedScroll = editorFlick.contentY
        editor.text = backend.text
        editor.cursorPosition = Math.min(savedPos, editor.text.length)
        editorFlick.contentY = Math.min(savedScroll, Math.max(0, editorFlick.contentHeight - editorFlick.height))
        lastTextLen = editor.text.length
        loadingEditorText = false
        updateCursorStats()
    }

    function syncPreviewFromBackend(force) {
        if (!force && previewText.activeFocus)
            return
        syncingPreview = true
        const savedScroll = previewFlick.contentY
        previewText.text = backend.renderedHtml
        previewLastCursorPos = previewText.cursorPosition
        previewLastTextLen = previewText.length
        previewPendingScrollToCursor = false
        previewFlick.contentY = force
            ? 0
            : Math.min(savedScroll, Math.max(0, previewFlick.contentHeight - previewFlick.height))
        syncingPreview = false
    }

    function isPasteKeyEvent(event) {
        const isV = event.key === Qt.Key_V
            && ((event.modifiers & Qt.ControlModifier) || (event.modifiers & Qt.MetaModifier))
            && !(event.modifiers & Qt.AltModifier)
        const isShiftIns = event.key === Qt.Key_Insert && (event.modifiers & Qt.ShiftModifier)
        return isV || isShiftIns
    }

    property string pendingImagePane: "edit"
    property int pendingImagePos: 0
    property int pendingImageMaxW: 520

    function insertEditorMarkdownAt(start, end, markdown) {
        editor.forceActiveFocus()
        editor.remove(start, end)
        editor.insert(start, markdown)
        editor.cursorPosition = start + markdown.length
        updateCursorStats()
        win.requestScrollCursorIntoView()
    }

    function pasteIntoActivePane() {
        if (win.activePane === "preview" && backend.viewMode !== 0) {
            previewText.forceActiveFocus()
            const maxW = Math.max(180, Math.floor(previewText.width - 56))
            if (!backend.assetsDirectoryExists() && backend.clipboardHasImage()) {
                if (backend.stashPendingClipboardImage()) {
                    win.pendingImagePane = "preview"
                    win.pendingImagePos = previewText.cursorPosition
                    win.pendingImageMaxW = maxW
                    assetsDirDialog.open()
                    return
                }
            }
            if (backend.pasteIntoRichDocument(previewText.textDocument, previewText.cursorPosition, maxW))
                return
            previewText.paste()
            return
        }
        editor.forceActiveFocus()
        if (!backend.assetsDirectoryExists() && backend.clipboardHasImage()) {
            if (backend.stashPendingClipboardImage()) {
                win.pendingImagePane = "edit"
                win.pendingImagePos = Math.min(editor.selectionStart, editor.selectionEnd)
                assetsDirDialog.open()
                return
            }
        }
        const res = backend.pasteImageFromClipboardForEditor()
        if (res && res.handled) {
            if (res.ok && res.markdown !== undefined) {
                const start = Math.min(editor.selectionStart, editor.selectionEnd)
                const end = Math.max(editor.selectionStart, editor.selectionEnd)
                win.insertEditorMarkdownAt(start, end, res.markdown)
            }
            return
        }
        editor.paste()
    }

    function updateCursorStats() {
        var pos = Math.min(editor.cursorPosition, editor.text.length)
        var before = editor.text.slice(0, pos)
        var nl = before.lastIndexOf("\n")
        var lines = before.split("\n").length
        var col = nl < 0 ? pos + 1 : pos - nl
        backend.cursorLine = lines
        backend.cursorColumn = col
    }

    function applyFormat(action) {
        if (win.activePane === "preview" && backend.viewMode !== 0) {
            previewText.forceActiveFocus()
            backend.applyRichTextFormat(previewText.textDocument, previewText.selectionStart,
                                        previewText.selectionEnd, action)
            return
        }
        var edit = backend.computeFormatEdit(action, editor.text, editor.selectionStart, editor.selectionEnd)
        if (!edit || edit.replacement === undefined)
            return
        editor.forceActiveFocus()
        // Use TextEdit remove/insert so formatting merges into the native undo stack.
        editor.remove(edit.start, edit.end)
        editor.insert(edit.start, edit.replacement)
        editor.select(edit.selStart, edit.selEnd)
        updateCursorStats()
    }

    function handleEditAction(action) {
        if (action === "paste") {
            win.pasteIntoActivePane()
            return
        }
        const target = (win.activePane === "preview" && backend.viewMode !== 0) ? previewText : editor
        target.forceActiveFocus()
        switch (action) {
        case "undo":      target.undo(); break
        case "redo":      target.redo(); break
        case "cut":       target.cut(); break
        case "copy":      target.copy(); break
        case "selectall": target.selectAll(); break
        }
    }

    function applyProofFix(start, end, replacement) {
        editor.forceActiveFocus()
        editor.remove(start, end)
        editor.insert(start, replacement)
        editor.cursorPosition = start + replacement.length
        updateCursorStats()
        backend.checkProofreadingNow()
    }

    function openContextMenuAtCursor() {
        if (win.activePane === "preview" && backend.viewMode !== 0) {
            const prect = previewText.positionToRectangle(previewText.cursorPosition)
            const ppt = previewText.mapToItem(win.contentItem, prect.x, prect.y + prect.height + 4)
            contextMenu.activeIssue = { found: false }
            contextMenu.openAt(ppt.x, ppt.y, win.width, win.height, true)
            return
        }
        const rect = editor.positionToRectangle(editor.cursorPosition)
        const pt = editor.mapToItem(win.contentItem, rect.x, rect.y + rect.height + 4)
        contextMenu.activeIssue = backend.proofIssueAt(editor.cursorPosition)
        contextMenu.openAt(pt.x, pt.y, win.width, win.height, true)
    }

    function requestGuardedAction(actionName) {
        if (backend.modified) {
            pendingAction = actionName
            unsavedDialog.open()
            return
        }
        runPendingAction(actionName)
    }

    function runPendingAction(actionName) {
        pendingAction = ""
        if (actionName === "new") {
            backend.newDocument()
            editor.forceActiveFocus()
        } else if (actionName === "open") {
            backend.requestOpen()
        } else if (actionName.indexOf("open_path:") === 0) {
            const targetPath = actionName.slice(10)
            backend.openPath(targetPath)
            editor.forceActiveFocus()
        } else if (actionName === "quit") {
            Qt.quit()
        } else if (actionName === "restart") {
            backend.updateManager.restartApplication()
        }
    }

    function requestGitPush() {
        const fm = backend.folderManager
        if (!fm || !fm.hasGitRepo)
            return
        if (fm.gitDirtyCount > 0) {
            gitCommitDialog.open()
            return
        }
        fm.gitPushOnly()
    }

    function prefillFindFromSelection() {
        const sel = editor.selectedText
        if (sel.length > 0 && sel.indexOf("\n") < 0 && sel.indexOf("\u2029") < 0)
            findInput.text = sel
    }

    function openFind() {
        prefillFindFromSelection()
        findOpen = true
        findInput.forceActiveFocus()
        findInput.selectAll()
        if (findInput.text !== "")
            runFindUpdate()
    }

    function openReplace() {
        prefillFindFromSelection()
        findOpen = true
        replaceOpen = true
        if (findInput.text !== "") {
            runFindUpdate()
            replaceInput.forceActiveFocus()
            replaceInput.selectAll()
        } else {
            findInput.forceActiveFocus()
        }
    }

    function closeFind() {
        findOpen = false
        replaceOpen = false
        editor.forceActiveFocus()
    }

    function runFindUpdate() {
        var res = backend.updateFind(findInput.text, findCaseSensitive, editor.selectionStart)
        if (res.found) {
            editor.select(res.start, res.end)
            scrollCursorIntoView()
        }
    }

    function runFindNext() {
        var res = backend.findNext(findInput.text, findCaseSensitive, editor.selectionStart)
        if (res.found) {
            editor.select(res.start, res.end)
            scrollCursorIntoView()
        }
    }

    function runFindPrev() {
        var res = backend.findPrev(findInput.text, findCaseSensitive, editor.selectionStart)
        if (res.found) {
            editor.select(res.start, res.end)
            scrollCursorIntoView()
        }
    }

    function runReplaceOne() {
        if (findInput.text === "")
            return
        const res = backend.replaceOne(findInput.text, replaceInput.text, findCaseSensitive,
                                       editor.selectionStart, editor.selectionEnd)
        if (res.replaced) {
            backend.applyTextEdit(editor.textDocument, res.start, res.end, res.replacement)
            const next = backend.updateFind(findInput.text, findCaseSensitive, res.nextFrom)
            if (next.found) {
                editor.select(next.start, next.end)
                scrollCursorIntoView()
            } else {
                editor.cursorPosition = res.nextFrom
            }
            if (backend.viewMode === 2)
                win.syncPreviewFromBackend(true)
            updateCursorStats()
        } else if (res.found) {
            editor.select(res.start, res.end)
            scrollCursorIntoView()
        }
    }

    function runReplaceAll() {
        if (findInput.text === "")
            return
        const res = backend.replaceAll(findInput.text, replaceInput.text, findCaseSensitive)
        if (res.count > 0) {
            backend.applyTextEdit(editor.textDocument, res.start, res.end, res.replacement)
            editor.cursorPosition = res.start
            backend.updateFind(findInput.text, findCaseSensitive, 0)
            if (backend.viewMode === 2)
                win.syncPreviewFromBackend(true)
            updateCursorStats()
        }
    }

    function requestScrollCursorIntoView() {
        if (win.loadingEditorText)
            return
        win.pendingScrollToCursor = true
        Qt.callLater(win.flushScrollToCursor)
    }

    function flushScrollToCursor() {
        if (!win.pendingScrollToCursor)
            return
        win.pendingScrollToCursor = false
        win.scrollCursorIntoView()
    }

    function scrollCursorIntoView() {
        if (win.loadingEditorText)
            return
        const r = editor.cursorRectangle
        if (r.height <= 0)
            return
        const topPad = 24
        const bottomPad = 28
        const maxScroll = Math.max(0, editorFlick.contentHeight - editorFlick.height)
        if (r.y < editorFlick.contentY + topPad) {
            editorFlick.contentY = Math.max(0, Math.min(maxScroll, r.y - topPad))
        } else if (r.y + r.height > editorFlick.contentY + editorFlick.height - bottomPad) {
            editorFlick.contentY = Math.max(0, Math.min(maxScroll, r.y + r.height + bottomPad - editorFlick.height))
        }
    }

    function requestScrollPreviewCursorIntoView() {
        if (win.syncingPreview)
            return
        win.previewPendingScrollToCursor = true
        Qt.callLater(win.flushPreviewScrollToCursor)
    }

    function flushPreviewScrollToCursor() {
        if (!win.previewPendingScrollToCursor)
            return
        win.previewPendingScrollToCursor = false
        if (win.syncingPreview)
            return
        const r = previewText.cursorRectangle
        if (r.height <= 0)
            return
        const topPad = 24
        const bottomPad = 28
        const maxScroll = Math.max(0, previewFlick.contentHeight - previewFlick.height)
        if (r.y < previewFlick.contentY + topPad) {
            previewFlick.contentY = Math.max(0, Math.min(maxScroll, r.y - topPad))
        } else if (r.y + r.height > previewFlick.contentY + previewFlick.height - bottomPad) {
            previewFlick.contentY = Math.max(0, Math.min(maxScroll, r.y + r.height + bottomPad - previewFlick.height))
        }
    }

    function formatPad(num, digits) {
        var s = String(num)
        while (s.length < digits)
            s = "0" + s
        return s
    }

    // Applies scaled wheel/trackpad scrolling so both mouse wheels and
    // touchpads feel crisp and honor the user's scroll speed setting.
    function applyWheelScroll(flick, wheelEvent) {
        const scale = backend.scrollSpeed
        let delta = 0
        if (wheelEvent.pixelDelta && wheelEvent.pixelDelta.y !== 0) {
            delta = wheelEvent.pixelDelta.y * scale
        } else if (wheelEvent.angleDelta && wheelEvent.angleDelta.y !== 0) {
            // Base step of 64px per wheel notch (120 angle units); default 1.5x = 96px.
            delta = (wheelEvent.angleDelta.y / 120.0) * (64.0 * scale)
        } else {
            return
        }
        win.pendingScrollToCursor = false
        win.previewPendingScrollToCursor = false
        const maxScroll = Math.max(0, flick.contentHeight - flick.height)
        flick.contentY = Math.max(0, Math.min(maxScroll, flick.contentY - delta))
        wheelEvent.accepted = true
    }

    function viewModeLabel() {
        if (backend.viewMode === 0) return qsTr("EDIT")
        if (backend.viewMode === 2) return qsTr("PREVIEW")
        return qsTr("SPLIT")
    }

    Connections {
        target: backend
        function onDocumentReplaced() {
            win.syncEditorFromBackend()
            win.syncPreviewFromBackend(true)
        }
        function onDocumentEditedFromPreview() {
            win.syncEditorFromPreviewEdit()
        }
        function onRenderedHtmlChanged() {
            win.syncPreviewFromBackend(false)
        }
        function onSaveSucceeded() {
            if (win.pendingAction !== "")
                win.runPendingAction(win.pendingAction)
        }
        function onSaveFailed() {
            win.pendingAction = ""
        }
    }

    onClosing: function(close) {
        backend.windowWidth = win.width
        backend.windowHeight = win.height
        backend.splitRatio = win.splitRatio
        if (backend.modified && pendingAction !== "quit_confirmed") {
            close.accepted = false
            pendingAction = "quit"
            unsavedDialog.open()
        }
    }

    Timer {
        id: windowSaveTimer
        interval: 400
        repeat: false
        onTriggered: {
            backend.windowWidth = win.width
            backend.windowHeight = win.height
        }
    }
    onWidthChanged: if (visible) windowSaveTimer.restart()
    onHeightChanged: if (visible) windowSaveTimer.restart()

    Component.onCompleted: {
        win.width = backend.windowWidth
        win.height = backend.windowHeight
        win.splitRatio = backend.splitRatio
        win.leftNavWidth = backend.leftNavWidth
        syncEditorFromBackend()
        syncPreviewFromBackend(true)
        backend.attachHighlighter(editor.textDocument)
        editor.forceActiveFocus()
    }

    // Editor-safe keyboard shortcuts (Ctrl combinations + F1 so typing is never hijacked).
    Shortcut { sequence: "F1"; onActivated: helpDialog.opened ? helpDialog.close() : helpDialog.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: helpDialog.opened ? helpDialog.close() : helpDialog.open() }
    Shortcut { sequence: "Ctrl+,"; onActivated: settingsDialog.opened ? settingsDialog.close() : settingsDialog.open() }
    Shortcut { sequence: "Ctrl+Shift+G"; onActivated: win.proofPanelOpen = !win.proofPanelOpen }
    Shortcut { sequence: "Ctrl+Shift+D"; onActivated: dictionaryDialog.opened ? dictionaryDialog.close() : dictionaryDialog.open() }
    Shortcut { sequence: "Ctrl+Shift+E"; onActivated: backend.leftNavVisible = !backend.leftNavVisible }
    Shortcut { sequence: "Ctrl+Shift+O"; onActivated: backend.requestOpenFolder() }
    Shortcut { sequence: "Ctrl+N"; onActivated: win.requestGuardedAction("new") }
    Shortcut { sequence: "Ctrl+O"; onActivated: win.requestGuardedAction("open") }
    Shortcut { sequence: "Ctrl+S"; onActivated: backend.save() }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: backend.saveAs() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.requestGuardedAction("quit") }
    Shortcut { sequence: "Ctrl+F"; onActivated: win.openFind() }
    Shortcut { sequence: "Ctrl+R"; onActivated: win.openReplace() }
    Shortcut { sequence: "F3"; enabled: win.findOpen; onActivated: win.runFindNext() }
    Shortcut { sequence: "Shift+F3"; enabled: win.findOpen; onActivated: win.runFindPrev() }
    Shortcut { sequence: "Escape"; enabled: win.findOpen && !contextMenu.opened && !helpDialog.opened && !settingsDialog.opened && !dictionaryDialog.opened && !unsavedDialog.opened && !gitCommitDialog.opened && !assetsDirDialog.opened; onActivated: win.closeFind() }

    Shortcut { sequence: "Ctrl+1"; onActivated: { backend.viewMode = 0; win.activePane = "edit"; editor.forceActiveFocus() } }
    Shortcut { sequence: "Ctrl+2"; onActivated: backend.viewMode = 1 }
    Shortcut { sequence: "Ctrl+3"; onActivated: { backend.viewMode = 2; win.activePane = "preview"; previewText.forceActiveFocus() } }

    Shortcut { sequence: "Ctrl+B"; onActivated: win.applyFormat("bold") }
    Shortcut { sequence: "Ctrl+I"; onActivated: win.applyFormat("italic") }
    Shortcut { sequence: "Ctrl+Shift+X"; onActivated: win.applyFormat("strike") }
    Shortcut { sequence: "Ctrl+`"; onActivated: win.applyFormat("code") }
    Shortcut { sequence: "Ctrl+K"; onActivated: win.applyFormat("link") }
    Shortcut { sequence: "Ctrl+Shift+M"; onActivated: win.openContextMenuAtCursor() }

    Shortcut { sequence: "Ctrl+Shift+P"; onActivated: backend.cyclePalette() }
    Shortcut { sequence: "Ctrl+Shift+L"; onActivated: backend.scanlinesEnabled = !backend.scanlinesEnabled }
    Shortcut { sequence: "Ctrl++"; onActivated: backend.zoomIn() }
    Shortcut { sequence: "Ctrl+="; onActivated: backend.zoomIn() }
    Shortcut { sequence: "Ctrl+-"; onActivated: backend.zoomOut() }
    Shortcut { sequence: "Ctrl+0"; onActivated: backend.zoomReset() }

    Item {
        id: rootMirror
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        // Outer metallic Pip-Boy unit bezel padding.
        Rectangle {
            id: screenBezel
            anchors.fill: parent
            anchors.margins: 8
            color: p.screenBg
            border.color: p.borderBright
            border.width: 2
            radius: Math.min(6, theme.radius + 2)
            clip: true

            // Subtle corner bracket accents on the bezel.
            Repeater {
                model: [
                    { x: 0, y: 0 },
                    { x: screenBezel.width - 14, y: 0 },
                    { x: 0, y: screenBezel.height - 14 },
                    { x: screenBezel.width - 14, y: screenBezel.height - 14 }
                ]
                delegate: Rectangle {
                    required property var modelData
                    x: modelData.x
                    y: modelData.y
                    width: 14
                    height: 14
                    color: "transparent"
                    border.color: p.fgBright
                    border.width: 1
                    opacity: 0.35
                }
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // === TOP PIP-BOY HEADER & STEPPED TAB BAR ===
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    color: p.surfaceBg

                    // Signature bottom horizontal phosphor line.
                    Rectangle {
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 2
                        color: p.borderBright
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 10

                        // Brand & active file status.
                        RowLayout {
                            spacing: 8
                            Layout.minimumWidth: 160

                            PipButton {
                                objectName: "navToggleButton"
                                iconName: "sidebar"
                                active: backend.leftNavVisible
                                toolTipText: qsTr("Toggle left nav (Ctrl+Shift+E)")
                                fgColor: p.fg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: backend.leftNavVisible = !backend.leftNavVisible
                            }

                            Rectangle {
                                Layout.preferredWidth: 8
                                Layout.preferredHeight: 24
                                color: p.fgBright
                            }

                            ColumnLayout {
                                spacing: 0

                                Text {
                                    text: "PIP-MARK 3000"
                                    color: p.fgBright
                                    font.family: win.monoFont
                                    font.pixelSize: 13
                                    font.bold: true
                                    font.letterSpacing: 1.4
                                }

                                RowLayout {
                                    spacing: 6

                                    Text {
                                        objectName: "fileNameLabel"
                                        text: backend.fileName
                                        color: p.fgDim
                                        font.family: win.monoFont
                                        font.pixelSize: 10
                                        elide: Text.ElideMiddle
                                        Layout.maximumWidth: 200
                                    }

                                    Text {
                                        objectName: "modifiedBadge"
                                        visible: backend.modified
                                        text: qsTr("[MOD]")
                                        color: p.accent
                                        font.family: win.monoFont
                                        font.pixelSize: 10
                                        font.bold: true
                                    }
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        // Classic Pip-Boy View Tabs: EDIT | SPLIT | PREVIEW
                        RowLayout {
                            Layout.alignment: Qt.AlignBottom
                            spacing: 6

                            Repeater {
                                model: [
                                    { mode: 0, label: qsTr("EDIT"),    tip: "Ctrl+1" },
                                    { mode: 1, label: qsTr("SPLIT"),   tip: "Ctrl+2" },
                                    { mode: 2, label: qsTr("PREVIEW"), tip: "Ctrl+3" }
                                ]
                                delegate: Item {
                                    id: tabItem
                                    required property var modelData
                                    objectName: "tabMode_" + modelData.mode
                                    readonly property bool selected: backend.viewMode === modelData.mode
                                    Layout.preferredWidth: tabLabel.implicitWidth + 28
                                    Layout.preferredHeight: 34

                                    Accessible.role: Accessible.PageTab
                                    Accessible.name: tabItem.modelData.label

                                    Rectangle {
                                        anchors.fill: parent
                                        anchors.bottomMargin: tabItem.selected ? 0 : 2
                                        color: tabItem.selected ? p.screenBg : (tabMouse.containsMouse ? p.codeBg : "transparent")
                                        border.color: tabItem.selected ? p.borderBright : (tabMouse.containsMouse ? p.border : "transparent")
                                        border.width: tabItem.selected ? 2 : 1

                                        // Cover the bottom line when selected for authentic stepped-tab look.
                                        Rectangle {
                                            visible: tabItem.selected
                                            anchors.bottom: parent.bottom
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.leftMargin: 2
                                            anchors.rightMargin: 2
                                            height: 3
                                            color: p.screenBg
                                        }
                                    }

                                    Text {
                                        id: tabLabel
                                        anchors.centerIn: parent
                                        anchors.verticalCenterOffset: tabItem.selected ? 0 : -1
                                        text: tabItem.modelData.label
                                        color: tabItem.selected ? p.fgBright : (tabMouse.containsMouse ? p.fg : p.fgDim)
                                        font.family: win.monoFont
                                        font.pixelSize: 12
                                        font.bold: true
                                        font.letterSpacing: 1.5
                                    }

                                    MouseArea {
                                        id: tabMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            backend.viewMode = tabItem.modelData.mode
                                            if (tabItem.modelData.mode === 2) {
                                                win.activePane = "preview"
                                                previewText.forceActiveFocus()
                                            } else {
                                                win.activePane = "edit"
                                                editor.forceActiveFocus()
                                            }
                                        }
                                    }

                                    ToolTip.visible: tabMouse.containsMouse
                                    ToolTip.delay: 500
                                    ToolTip.text: tabItem.modelData.tip
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        // Quick file & utility action buttons.
                        RowLayout {
                            spacing: 4

                            PipButton {
                                iconName: "new"
                                toolTipText: qsTr("New document (Ctrl+N)")
                                fgColor: p.fg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: win.requestGuardedAction("new")
                            }

                            PipButton {
                                iconName: "open"
                                toolTipText: qsTr("Open file (Ctrl+O)")
                                fgColor: p.fg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: win.requestGuardedAction("open")
                            }

                            PipButton {
                                objectName: "openFolderButton"
                                iconName: "openfolder"
                                toolTipText: qsTr("Open folder (Ctrl+Shift+O)")
                                fgColor: p.fg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: backend.requestOpenFolder()
                            }

                            PipButton {
                                iconName: "save"
                                toolTipText: qsTr("Save file (Ctrl+S)")
                                fgColor: backend.modified ? p.accent : p.fg
                                activeBg: backend.modified ? p.accent : p.fg
                                activeFg: p.screenBg
                                borderColor: backend.modified ? p.accent : p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: backend.save()
                            }

                            PipButton {
                                iconName: "find"
                                active: win.findOpen
                                toolTipText: qsTr("Find (Ctrl+F)")
                                fgColor: p.fg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: win.findOpen ? win.closeFind() : win.openFind()
                            }

                            PipButton {
                                iconName: "settings"
                                active: settingsDialog.opened
                                toolTipText: qsTr("Settings (Ctrl+,)")
                                fgColor: p.fg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: settingsDialog.open()
                            }

                            PipButton {
                                iconName: "help"
                                toolTipText: qsTr("Shortcuts & help (F1)")
                                fgColor: p.fg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: helpDialog.open()
                            }
                        }
                    }
                }

                // === FIND & REPLACE BAR (COLLAPSIBLE) ===
                Rectangle {
                    id: findBar
                    objectName: "findBar"
                    visible: win.findOpen
                    Layout.fillWidth: true
                    Layout.preferredHeight: findReplaceColumn.implicitHeight + 12
                    color: p.codeBg

                    Rectangle {
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 1
                        color: p.border
                    }

                    ColumnLayout {
                        id: findReplaceColumn
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 6
                        anchors.bottomMargin: 6
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: qsTr("FIND:")
                                color: p.accent
                                font.family: win.monoFont
                                font.pixelSize: 11
                                font.bold: true
                                Layout.preferredWidth: 62
                            }

                            Rectangle {
                                Layout.preferredWidth: 210
                                Layout.minimumWidth: 120
                                Layout.preferredHeight: 26
                                color: p.screenBg
                                border.color: findInput.activeFocus ? p.borderBright : p.border
                                border.width: 1

                                TextInput {
                                    id: findInput
                                    objectName: "findInput"
                                    Accessible.role: Accessible.EditableText
                                    Accessible.name: qsTr("Find in document")
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    verticalAlignment: TextInput.AlignVCenter
                                    color: p.fgBright
                                    selectionColor: p.selectionBg
                                    selectedTextColor: p.fgBright
                                    font.family: win.monoFont
                                    font.pixelSize: 12
                                    clip: true
                                    onTextChanged: win.runFindUpdate()
                                    Keys.onReturnPressed: function(event) {
                                        if (event.modifiers & Qt.ShiftModifier)
                                            win.runFindPrev()
                                        else
                                            win.runFindNext()
                                    }
                                    Keys.onEscapePressed: win.closeFind()
                                }
                            }

                            Text {
                                text: findInput.text === ""
                                      ? qsTr("0 / 0")
                                      : (backend.matchCount === 0
                                         ? qsTr("NO MATCH")
                                         : "%1 / %2".arg(backend.currentMatchIndex + 1).arg(backend.matchCount))
                                color: backend.matchCount === 0 && findInput.text !== "" ? p.accent : p.fgDim
                                font.family: win.monoFont
                                font.pixelSize: 11
                                Layout.minimumWidth: 68
                            }

                            PipButton {
                                text: "Aa"
                                active: win.findCaseSensitive
                                fgColor: p.fg
                                activeBg: p.accent
                                activeFg: p.accentFg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                toolTipText: qsTr("Match case")
                                onClicked: {
                                    win.findCaseSensitive = !win.findCaseSensitive
                                    win.runFindUpdate()
                                }
                            }

                            PipButton {
                                text: qsTr("PREV")
                                fgColor: p.fg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: win.runFindPrev()
                            }

                            PipButton {
                                text: qsTr("NEXT")
                                fgColor: p.fg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: win.runFindNext()
                            }

                            PipButton {
                                objectName: "toggleReplaceButton"
                                text: qsTr("REPLACE")
                                active: win.replaceOpen
                                fgColor: p.fg
                                activeBg: p.accent
                                activeFg: p.accentFg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                toolTipText: qsTr("Toggle replace (Ctrl+R)")
                                onClicked: {
                                    win.replaceOpen = !win.replaceOpen
                                    if (win.replaceOpen) {
                                        replaceInput.forceActiveFocus()
                                        replaceInput.selectAll()
                                    }
                                }
                            }

                            Item { Layout.fillWidth: true }

                            PipButton {
                                text: "×"
                                fgColor: p.fgDim
                                activeBg: p.accent
                                activeFg: p.accentFg
                                borderColor: p.border
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: win.closeFind()
                            }
                        }

                        RowLayout {
                            id: replaceRow
                            objectName: "replaceRow"
                            visible: win.replaceOpen
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: qsTr("REPLACE:")
                                color: p.accent
                                font.family: win.monoFont
                                font.pixelSize: 11
                                font.bold: true
                                Layout.preferredWidth: 62
                            }

                            Rectangle {
                                Layout.preferredWidth: 210
                                Layout.minimumWidth: 120
                                Layout.preferredHeight: 26
                                color: p.screenBg
                                border.color: replaceInput.activeFocus ? p.borderBright : p.border
                                border.width: 1

                                TextInput {
                                    id: replaceInput
                                    objectName: "replaceInput"
                                    Accessible.role: Accessible.EditableText
                                    Accessible.name: qsTr("Replace with")
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    verticalAlignment: TextInput.AlignVCenter
                                    color: p.fgBright
                                    selectionColor: p.selectionBg
                                    selectedTextColor: p.fgBright
                                    font.family: win.monoFont
                                    font.pixelSize: 12
                                    clip: true
                                    Keys.onReturnPressed: win.runReplaceOne()
                                    Keys.onEscapePressed: win.closeFind()
                                }
                            }

                            PipButton {
                                objectName: "replaceOneButton"
                                text: qsTr("REPLACE")
                                enabled: findInput.text !== "" && backend.matchCount > 0
                                fgColor: p.fgBright
                                bgColor: p.screenBg
                                activeBg: p.fg
                                activeFg: p.screenBg
                                borderColor: p.borderBright
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: win.runReplaceOne()
                            }

                            PipButton {
                                objectName: "replaceAllButton"
                                text: qsTr("REPLACE ALL")
                                enabled: findInput.text !== "" && backend.matchCount > 0
                                fgColor: p.accent
                                bgColor: p.screenBg
                                activeBg: p.accent
                                activeFg: p.accentFg
                                borderColor: p.accent
                                cornerRadius: theme.radius
                                fontFamily: win.monoFont
                                onClicked: win.runReplaceAll()
                            }

                            Item { Layout.fillWidth: true }
                        }
                    }
                }

                // === MAIN WORKSPACE: COLLAPSIBLE LEFT NAV + EDIT / SPLIT / PREVIEW ===
                Item {
                    id: workspaceHost
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    readonly property real navWidth: backend.leftNavVisible
                        ? Math.min(win.leftNavWidth, Math.max(180, Math.floor(win.width * 0.42)))
                        : 0
                    readonly property real navDividerWidth: backend.leftNavVisible ? 5 : 0

                    FolderNavPanel {
                        id: folderNav
                        visible: backend.leftNavVisible
                        x: 0
                        y: 0
                        width: workspaceHost.navWidth
                        height: workspaceHost.height
                        themeColors: win.p
                        fontFamily: win.monoFont
                        cornerRadius: theme.radius
                        rightToLeft: win.rightToLeft
                        onOpenFolderRequested: backend.requestOpenFolder()
                        onOpenFileRequested: function(filePath) {
                            if (filePath === backend.filePath)
                                return
                            win.requestGuardedAction("open_path:" + filePath)
                        }
                        onGitPushRequested: win.requestGitPush()
                        onCollapseRequested: backend.leftNavVisible = false
                    }

                    Rectangle {
                        id: navDivider
                        objectName: "navDivider"
                        visible: backend.leftNavVisible
                        x: workspaceHost.navWidth
                        y: 0
                        width: workspaceHost.navDividerWidth
                        height: workspaceHost.height
                        color: navDividerMouse.pressed || navDividerMouse.containsMouse ? p.surfaceBg : p.codeBg

                        Rectangle {
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: navDividerMouse.pressed || navDividerMouse.containsMouse ? 2 : 1
                            color: navDividerMouse.pressed || navDividerMouse.containsMouse ? p.fgBright : p.border
                        }

                        MouseArea {
                            id: navDividerMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.SplitHCursor
                            property real startX: 0
                            property int startWidth: 248
                            onPressed: function(mouse) {
                                startX = mapToItem(workspaceHost, mouse.x, mouse.y).x
                                startWidth = win.leftNavWidth
                            }
                            onPositionChanged: function(mouse) {
                                if (!pressed)
                                    return
                                const curX = mapToItem(workspaceHost, mouse.x, mouse.y).x
                                const maxW = Math.min(420, Math.max(180, Math.floor(workspaceHost.width * 0.42)))
                                win.leftNavWidth = Math.max(180, Math.min(maxW, Math.round(startWidth + (curX - startX))))
                            }
                            onReleased: backend.leftNavWidth = win.leftNavWidth
                            onDoubleClicked: {
                                win.leftNavWidth = 248
                                backend.leftNavWidth = 248
                            }
                        }
                    }

                    Item {
                        id: workspace
                        x: workspaceHost.navWidth + workspaceHost.navDividerWidth
                        y: 0
                        width: workspaceHost.width - workspaceHost.navWidth - workspaceHost.navDividerWidth
                        height: workspaceHost.height

                    readonly property bool showEditor: backend.viewMode === 0 || backend.viewMode === 1
                    readonly property bool showPreview: backend.viewMode === 1 || backend.viewMode === 2
                    readonly property bool isSplit: backend.viewMode === 1
                    readonly property real dividerWidth: isSplit ? 8 : 0
                    readonly property real editorPaneWidth: isSplit
                        ? Math.floor((width - dividerWidth) * win.splitRatio)
                        : (showEditor ? width : 0)

                    // --- MARKDOWN EDITOR PANE ---
                    Rectangle {
                        id: editorPane
                        objectName: "editorPane"
                        visible: workspace.showEditor
                        x: 0
                        y: 0
                        width: workspace.editorPaneWidth
                        height: workspace.height
                        color: p.screenBg

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 0

                            // Pane sub-header.
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 28
                                color: p.codeBg

                                Rectangle {
                                    anchors.bottom: parent.bottom
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    height: 1
                                    color: p.border
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 8

                                    Text {
                                        text: qsTr("[ SRC // MARKDOWN ]")
                                        color: p.fg
                                        font.family: win.monoFont
                                        font.pixelSize: 10
                                        font.bold: true
                                        font.letterSpacing: 1
                                    }

                                    Item { Layout.fillWidth: true }

                                    Text {
                                        text: qsTr("R-CLICK: ICONS")
                                        color: p.fgDim
                                        font.family: win.monoFont
                                        font.pixelSize: 9
                                        font.letterSpacing: 0.8
                                    }

                                    MouseArea {
                                        id: toolkitHintMouse
                                        objectName: "mdToolkitButton"
                                        Layout.preferredWidth: Math.max(24, toolkitBadge.implicitWidth)
                                        Layout.preferredHeight: 24
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            win.activePane = "edit"
                                            win.openContextMenuAtCursor()
                                        }

                                        Accessible.role: Accessible.Button
                                        Accessible.name: qsTr("Open Markdown icon menu")

                                        Rectangle {
                                            id: toolkitBadge
                                            implicitWidth: badgeText.implicitWidth + 12
                                            implicitHeight: 24
                                            anchors.centerIn: parent
                                            color: toolkitHintMouse.containsMouse ? p.fg : "transparent"
                                            border.color: p.border
                                            border.width: 1

                                            Text {
                                                id: badgeText
                                                anchors.centerIn: parent
                                                text: qsTr("MD +")
                                                color: toolkitHintMouse.containsMouse ? p.screenBg : p.accent
                                                font.family: win.monoFont
                                                font.pixelSize: 9
                                                font.bold: true
                                            }
                                        }
                                    }
                                }
                            }

                            // Editor scrolling body with line-number gutter.
                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                // Line number gutter.
                                Rectangle {
                                    id: gutter
                                    x: 0
                                    y: 0
                                    width: 46
                                    height: parent.height
                                    color: p.codeBg
                                    clip: true

                                    Rectangle {
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.bottom: parent.bottom
                                        width: 1
                                        color: p.border
                                    }

                                    Item {
                                        id: lineNumbers
                                        x: 0
                                        y: -editorFlick.contentY
                                        width: gutter.width - 8
                                        height: editor.height

                                        // Compute each logical line's exact Y position from the editor
                                        // layout so line numbers stay aligned even when lines wrap.
                                        property int lineLayoutRev: 0
                                        Connections {
                                            target: editor
                                            function onPaintedHeightChanged() { lineNumbers.lineLayoutRev++ }
                                            function onWidthChanged() { lineNumbers.lineLayoutRev++ }
                                            function onTextChanged() { lineNumbers.lineLayoutRev++ }
                                        }
                                        Connections {
                                            target: backend
                                            function onSettingsChanged() { lineNumbers.lineLayoutRev++ }
                                            function onDocumentReplaced() { lineNumbers.lineLayoutRev++ }
                                        }

                                        Repeater {
                                            model: {
                                                // Depend on revision so positions recompute after layout changes.
                                                void(lineNumbers.lineLayoutRev)
                                                const txt = editor.text
                                                const rows = []
                                                let pos = 0
                                                let lineNo = 1
                                                const total = Math.max(1, txt.split("\n").length)
                                                const padWidth = total >= 1000 ? 4 : 3
                                                while (true) {
                                                    const r = editor.positionToRectangle(pos)
                                                    rows.push({
                                                        num: win.formatPad(lineNo, padWidth),
                                                        y: r.y,
                                                        h: r.height,
                                                        current: lineNo === backend.cursorLine
                                                    })
                                                    const nl = txt.indexOf("\n", pos)
                                                    if (nl < 0)
                                                        break
                                                    pos = nl + 1
                                                    lineNo++
                                                }
                                                return rows
                                            }
                                            delegate: Text {
                                                required property var modelData
                                                x: 0
                                                y: modelData.y
                                                width: lineNumbers.width
                                                height: modelData.h
                                                horizontalAlignment: Text.AlignRight
                                                verticalAlignment: Text.AlignTop
                                                text: modelData.num
                                                color: modelData.current ? p.fgBright : p.fgDim
                                                font.family: win.monoFont
                                                font.pixelSize: backend.fontSize
                                                font.bold: modelData.current
                                            }
                                        }
                                    }
                                }

                                Flickable {
                                    id: editorFlick
                                    objectName: "editorFlick"
                                    x: gutter.width
                                    y: 0
                                    width: parent.width - gutter.width
                                    height: parent.height
                                    clip: true
                                    contentWidth: width
                                    contentHeight: Math.max(height, editor.paintedHeight + 48)
                                    boundsBehavior: Flickable.StopAtBounds
                                    maximumFlickVelocity: Math.max(1200, 2500 * backend.scrollSpeed)

                                    ScrollBar.vertical: ScrollBar {
                                        policy: ScrollBar.AsNeeded
                                        contentItem: Rectangle {
                                            implicitWidth: 6
                                            color: p.borderBright
                                            opacity: 0.65
                                        }
                                        background: Rectangle {
                                            color: p.codeBg
                                        }
                                    }

                                    onContentYChanged: {
                                        if (backend.scrollSyncEnabled && workspace.isSplit && !win.syncingScroll) {
                                            const maxEd = Math.max(1, contentHeight - height)
                                            const maxPr = Math.max(0, previewFlick.contentHeight - previewFlick.height)
                                            win.syncingScroll = true
                                            previewFlick.contentY = Math.max(0, Math.min(maxPr, (contentY / maxEd) * maxPr))
                                            win.syncingScroll = false
                                        }
                                    }

                                    TextEdit {
                                        id: editor
                                        objectName: "markdownEditor"
                                        Accessible.role: Accessible.EditableText
                                        Accessible.name: qsTr("Markdown source editor")
                                        width: editorFlick.width - 12
                                        height: Math.max(editorFlick.height, paintedHeight + 48)
                                        leftPadding: 14
                                        rightPadding: 14
                                        topPadding: 14
                                        bottomPadding: 28
                                        color: p.fg
                                        selectionColor: p.selectionBg
                                        selectedTextColor: p.fgBright
                                        font.family: win.monoFont
                                        font.pixelSize: backend.fontSize
                                        wrapMode: TextEdit.Wrap
                                        selectByMouse: true
                                        persistentSelection: true
                                        tabStopDistance: font.pixelSize * 2.4

                                        cursorDelegate: Rectangle {
                                            id: pipCursor
                                            objectName: "pipCursor"
                                            z: 10
                                            width: Math.max(3, Math.round(editor.font.pixelSize * 0.2))
                                            color: p.fgBright
                                            visible: editor.activeFocus

                                            // Subtle dark halo keeps the caret clearly visible even on top
                                            // of bright ==highlight== bands and selection fills.
                                            Rectangle {
                                                anchors.fill: parent
                                                anchors.margins: -1
                                                z: -1
                                                color: "transparent"
                                                border.color: p.light ? Qt.rgba(1, 1, 1, 0.7) : Qt.rgba(0, 0, 0, 0.75)
                                                border.width: 1
                                            }

                                            function resetBlink() {
                                                blinkAnim.stop()
                                                pipCursor.opacity = 1.0
                                                if (editor.activeFocus && !backend.reducedMotion)
                                                    blinkAnim.start()
                                            }

                                            SequentialAnimation {
                                                id: blinkAnim
                                                loops: Animation.Infinite
                                                PauseAnimation { duration: 550 }
                                                NumberAnimation { target: pipCursor; property: "opacity"; to: 0.0; duration: 60 }
                                                PauseAnimation { duration: 400 }
                                                NumberAnimation { target: pipCursor; property: "opacity"; to: 1.0; duration: 60 }
                                            }

                                            Component.onCompleted: resetBlink()

                                            Connections {
                                                target: editor
                                                function onActiveFocusChanged() { pipCursor.resetBlink() }
                                                function onCursorPositionChanged() { pipCursor.resetBlink() }
                                                function onCursorRectangleChanged() { pipCursor.resetBlink() }
                                                function onTextChanged() { pipCursor.resetBlink() }
                                            }

                                            Connections {
                                                target: backend
                                                function onSettingsChanged() { pipCursor.resetBlink() }
                                            }

                                            Connections {
                                                target: win
                                                function onCursorClickReset() { pipCursor.resetBlink() }
                                            }
                                        }

                                        onTextChanged: {
                                            if (!win.loadingEditorText) {
                                                backend.updateTextFromEditor(text)
                                                win.updateCursorStats()
                                                if (text.length !== win.lastTextLen) {
                                                    win.lastTextLen = text.length
                                                    win.requestScrollCursorIntoView()
                                                }
                                            }
                                        }

                                        onCursorPositionChanged: {
                                            win.updateCursorStats()
                                            if (!win.loadingEditorText && editor.activeFocus
                                                    && editor.cursorPosition !== win.lastCursorPos) {
                                                win.lastCursorPos = editor.cursorPosition
                                                win.requestScrollCursorIntoView()
                                            }
                                        }

                                        onCursorRectangleChanged: {
                                            if (win.pendingScrollToCursor && !win.loadingEditorText && editor.activeFocus)
                                                Qt.callLater(win.flushScrollToCursor)
                                        }

                                        onActiveFocusChanged: {
                                            if (activeFocus)
                                                win.activePane = "edit"
                                        }

                                        Keys.priority: Keys.BeforeItem
                                        Keys.onShortcutOverride: function(event) {
                                            if (win.isPasteKeyEvent(event))
                                                event.accepted = true
                                        }
                                        Keys.onPressed: function(event) {
                                            if (win.isPasteKeyEvent(event)) {
                                                win.activePane = "edit"
                                                win.pasteIntoActivePane()
                                                event.accepted = true
                                            }
                                        }

                                        // Reset caret blink immediately even when clicking the exact same
                                        // position, without stealing left-button drag selection.
                                        TapHandler {
                                            acceptedButtons: Qt.LeftButton
                                            grabPermissions: PointerHandler.ApprovesTakeOverByAnything
                                            onTapped: {
                                                win.activePane = "edit"
                                                win.cursorClickReset()
                                            }
                                        }

                                        // Right-click opens the full Markdown Icon Menu right at the pointer
                                        // without interfering with left-click selection or wheel scrolling.
                                        TapHandler {
                                            acceptedButtons: Qt.RightButton
                                            onTapped: function(eventPoint) {
                                                win.activePane = "edit"
                                                const textPos = editor.positionAt(eventPoint.position.x, eventPoint.position.y)
                                                contextMenu.activeIssue = backend.proofIssueAt(textPos)
                                                const pt = editor.mapToItem(win.contentItem, eventPoint.position.x, eventPoint.position.y)
                                                contextMenu.openAt(pt.x, pt.y, win.width, win.height)
                                            }
                                        }
                                    }
                                }

                                // Drag-and-drop image overlay for the Markdown source editor.
                                DropArea {
                                    id: editorDropArea
                                    objectName: "editorDropArea"
                                    anchors.fill: editorFlick
                                    z: 10
                                    onDropped: function(drop) {
                                        if (!drop.hasUrls)
                                            return
                                        win.activePane = "edit"
                                        const pt = editorDropArea.mapToItem(editor, drop.x, drop.y)
                                        let insertPos = editor.positionAt(pt.x, pt.y)
                                        if (insertPos < 0)
                                            insertPos = editor.cursorPosition
                                        const imgUrls = []
                                        for (let i = 0; i < drop.urls.length; ++i) {
                                            const urlStr = drop.urls[i].toString()
                                            if (backend.isImageFileUrl(urlStr))
                                                imgUrls.push(urlStr)
                                        }
                                        if (imgUrls.length === 0)
                                            return
                                        if (!backend.assetsDirectoryExists()) {
                                            backend.stashPendingDroppedUrls(imgUrls)
                                            win.pendingImagePane = "edit"
                                            win.pendingImagePos = insertPos
                                            assetsDirDialog.open()
                                            return
                                        }
                                        const snippets = []
                                        for (let i = 0; i < imgUrls.length; ++i) {
                                            const res = backend.importImagePathForEditor(imgUrls[i])
                                            if (res && res.ok && res.markdown !== undefined)
                                                snippets.push(res.markdown)
                                        }
                                        if (snippets.length > 0) {
                                            const block = snippets.join("\n")
                                            win.insertEditorMarkdownAt(insertPos, insertPos, block)
                                        }
                                    }
                                }

                                Rectangle {
                                    anchors.fill: editorFlick
                                    anchors.margins: 8
                                    z: 11
                                    visible: editorDropArea.containsDrag
                                    color: p.surfaceBg
                                    opacity: 0.9
                                    border.width: 2
                                    border.color: p.accent

                                    Text {
                                        anchors.centerIn: parent
                                        text: qsTr("[ DROP IMAGE TO INSERT ]")
                                        color: p.fgBright
                                        font.family: win.monoFont
                                        font.pixelSize: 13
                                        font.bold: true
                                        font.letterSpacing: 1
                                    }
                                }

                                // Viewport-pinned wheel interceptor keeps scroll speed configurable
                                // without moving inside Flickable.contentItem or blocking clicks.
                                MouseArea {
                                    anchors.fill: editorFlick
                                    z: 20
                                    acceptedButtons: Qt.NoButton
                                    onWheel: function(wheel) {
                                        win.applyWheelScroll(editorFlick, wheel)
                                    }
                                }
                            }
                        }
                    }

                    // --- DRAGGABLE SPLIT DIVIDER ---
                    Rectangle {
                        id: splitDivider
                        objectName: "splitDivider"
                        visible: workspace.isSplit
                        x: workspace.editorPaneWidth
                        y: 0
                        width: workspace.dividerWidth
                        height: workspace.height
                        color: dividerMouse.pressed || dividerMouse.containsMouse ? p.surfaceBg : p.codeBg

                        Rectangle {
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: dividerMouse.pressed || dividerMouse.containsMouse ? 2 : 1
                            color: dividerMouse.pressed || dividerMouse.containsMouse ? p.fgBright : p.borderBright
                        }

                        // Center phosphor grip ticks.
                        Column {
                            anchors.centerIn: parent
                            spacing: 4
                            Repeater {
                                model: 5
                                Rectangle {
                                    width: 4
                                    height: 2
                                    color: dividerMouse.pressed || dividerMouse.containsMouse ? p.fgBright : p.fgDim
                                }
                            }
                        }

                        MouseArea {
                            id: dividerMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.SplitHCursor
                            property real startX: 0
                            property real startRatio: 0.5
                            onPressed: function(mouse) {
                                startX = mapToItem(workspace, mouse.x, mouse.y).x
                                startRatio = win.splitRatio
                            }
                            onPositionChanged: function(mouse) {
                                if (!pressed)
                                    return
                                var curX = mapToItem(workspace, mouse.x, mouse.y).x
                                var delta = (curX - startX) / Math.max(1, workspace.width)
                                win.splitRatio = Math.max(0.25, Math.min(0.75, startRatio + delta))
                            }
                            onReleased: backend.splitRatio = win.splitRatio
                            onDoubleClicked: {
                                win.splitRatio = 0.5
                                backend.splitRatio = 0.5
                            }
                        }
                    }

                    // --- LIVE RENDERED PREVIEW PANE ---
                    Rectangle {
                        id: previewPane
                        objectName: "previewPane"
                        visible: workspace.showPreview
                        x: workspace.isSplit ? workspace.editorPaneWidth + workspace.dividerWidth : 0
                        y: 0
                        width: workspace.isSplit
                            ? workspace.width - workspace.editorPaneWidth - workspace.dividerWidth
                            : (workspace.showPreview ? workspace.width : 0)
                        height: workspace.height
                        color: p.screenBg

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 0

                            // Preview sub-header.
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 28
                                color: p.codeBg

                                Rectangle {
                                    anchors.bottom: parent.bottom
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    height: 1
                                    color: p.border
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 8

                                    Text {
                                        text: qsTr("[ OUT // RENDERED ]")
                                        color: p.fg
                                        font.family: win.monoFont
                                        font.pixelSize: 10
                                        font.bold: true
                                        font.letterSpacing: 1
                                    }

                                    Item { Layout.fillWidth: true }

                                    Text {
                                        text: backend.scrollSyncEnabled && workspace.isSplit
                                              ? qsTr("SCROLL SYNC: ON")
                                              : qsTr("EDITABLE PREVIEW")
                                        color: p.fgDim
                                        font.family: win.monoFont
                                        font.pixelSize: 9
                                        font.letterSpacing: 0.8
                                    }

                                    MouseArea {
                                        id: previewToolkitMouse
                                        objectName: "previewMdToolkitButton"
                                        Layout.preferredWidth: Math.max(24, previewToolkitBadge.implicitWidth)
                                        Layout.preferredHeight: 24
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            win.activePane = "preview"
                                            previewText.forceActiveFocus()
                                            win.openContextMenuAtCursor()
                                        }

                                        Accessible.role: Accessible.Button
                                        Accessible.name: qsTr("Open Markdown icon menu in preview")

                                        Rectangle {
                                            id: previewToolkitBadge
                                            implicitWidth: previewBadgeText.implicitWidth + 12
                                            implicitHeight: 24
                                            anchors.centerIn: parent
                                            color: previewToolkitMouse.containsMouse ? p.fg : "transparent"
                                            border.color: p.border
                                            border.width: 1

                                            Text {
                                                id: previewBadgeText
                                                anchors.centerIn: parent
                                                text: qsTr("MD +")
                                                color: previewToolkitMouse.containsMouse ? p.screenBg : p.accent
                                                font.family: win.monoFont
                                                font.pixelSize: 9
                                                font.bold: true
                                            }
                                        }
                                    }
                                }
                            }

                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                Flickable {
                                    id: previewFlick
                                    objectName: "previewFlick"
                                    anchors.fill: parent
                                    clip: true
                                    contentWidth: width
                                    contentHeight: Math.max(height, previewText.paintedHeight + 48)
                                    boundsBehavior: Flickable.StopAtBounds
                                    maximumFlickVelocity: Math.max(1200, 2500 * backend.scrollSpeed)

                                ScrollBar.vertical: ScrollBar {
                                    policy: ScrollBar.AsNeeded
                                    contentItem: Rectangle {
                                        implicitWidth: 6
                                        color: p.borderBright
                                        opacity: 0.65
                                    }
                                    background: Rectangle {
                                        color: p.codeBg
                                    }
                                }

                                onContentYChanged: {
                                    if (backend.scrollSyncEnabled && workspace.isSplit && !win.syncingScroll) {
                                        const maxPr = Math.max(1, contentHeight - height)
                                        const maxEd = Math.max(0, editorFlick.contentHeight - editorFlick.height)
                                        win.syncingScroll = true
                                        editorFlick.contentY = Math.max(0, Math.min(maxEd, (contentY / maxPr) * maxEd))
                                        win.syncingScroll = false
                                    }
                                }

                                TextEdit {
                                    id: previewText
                                    objectName: "previewPaneText"
                                    Accessible.role: Accessible.EditableText
                                    Accessible.name: qsTr("Editable Markdown preview")
                                    readonly property int maxMeasureWidth: Math.max(540, backend.fontSize * 50)
                                    width: backend.viewMode === 2
                                           ? Math.min(previewFlick.width - 12, maxMeasureWidth)
                                           : (previewFlick.width - 12)
                                    height: Math.max(previewFlick.height, paintedHeight + 48)
                                    x: backend.viewMode === 2
                                       ? Math.max(0, Math.floor((previewFlick.width - 12 - width) / 2))
                                       : 0
                                    readOnly: false
                                    selectByMouse: true
                                    persistentSelection: true
                                    textFormat: TextEdit.RichText
                                    wrapMode: TextEdit.Wrap
                                    leftPadding: 20
                                    rightPadding: 20
                                    topPadding: 14
                                    bottomPadding: 28
                                    color: p.fg
                                    selectionColor: p.selectionBg
                                    selectedTextColor: p.fgBright
                                    font.family: win.monoFont
                                    font.pixelSize: backend.fontSize

                                    cursorDelegate: Rectangle {
                                        id: previewCursor
                                        objectName: "previewCursor"
                                        z: 10
                                        width: Math.max(3, Math.round(previewText.font.pixelSize * 0.2))
                                        color: p.fgBright
                                        visible: previewText.activeFocus

                                        Rectangle {
                                            anchors.fill: parent
                                            anchors.margins: -1
                                            z: -1
                                            color: "transparent"
                                            border.color: p.light ? Qt.rgba(1, 1, 1, 0.7) : Qt.rgba(0, 0, 0, 0.75)
                                            border.width: 1
                                        }

                                        function resetBlink() {
                                            previewBlinkAnim.stop()
                                            previewCursor.opacity = 1.0
                                            if (previewText.activeFocus && !backend.reducedMotion)
                                                previewBlinkAnim.start()
                                        }

                                        SequentialAnimation {
                                            id: previewBlinkAnim
                                            loops: Animation.Infinite
                                            PauseAnimation { duration: 550 }
                                            NumberAnimation { target: previewCursor; property: "opacity"; to: 0.0; duration: 60 }
                                            PauseAnimation { duration: 400 }
                                            NumberAnimation { target: previewCursor; property: "opacity"; to: 1.0; duration: 60 }
                                        }

                                        Component.onCompleted: resetBlink()

                                        Connections {
                                            target: previewText
                                            function onActiveFocusChanged() { previewCursor.resetBlink() }
                                            function onCursorPositionChanged() { previewCursor.resetBlink() }
                                            function onCursorRectangleChanged() { previewCursor.resetBlink() }
                                            function onTextChanged() { previewCursor.resetBlink() }
                                        }

                                        Connections {
                                            target: backend
                                            function onSettingsChanged() { previewCursor.resetBlink() }
                                        }

                                        Connections {
                                            target: win
                                            function onPreviewCursorClickReset() { previewCursor.resetBlink() }
                                        }
                                    }

                                    onActiveFocusChanged: {
                                        if (activeFocus)
                                            win.activePane = "preview"
                                    }

                                    onTextChanged: {
                                        if (!win.syncingPreview && previewText.activeFocus) {
                                            backend.updateTextFromPreviewDocument(previewText.textDocument)
                                            if (length !== win.previewLastTextLen) {
                                                win.previewLastTextLen = length
                                                win.requestScrollPreviewCursorIntoView()
                                            }
                                        }
                                    }

                                    onCursorPositionChanged: {
                                        if (!win.syncingPreview && previewText.activeFocus
                                                && previewText.cursorPosition !== win.previewLastCursorPos) {
                                            win.previewLastCursorPos = previewText.cursorPosition
                                            win.requestScrollPreviewCursorIntoView()
                                        }
                                    }

                                    onCursorRectangleChanged: {
                                        if (win.previewPendingScrollToCursor && !win.syncingPreview && previewText.activeFocus)
                                            Qt.callLater(win.flushPreviewScrollToCursor)
                                    }

                                    onLinkActivated: function(link) {
                                        backend.openExternalLink(link)
                                    }

                                    onWidthChanged: {
                                        backend.previewWidth = Math.max(180, Math.floor(width - 56))
                                    }

                                    Keys.priority: Keys.BeforeItem
                                    Keys.onShortcutOverride: function(event) {
                                        if (win.isPasteKeyEvent(event))
                                            event.accepted = true
                                    }
                                    Keys.onPressed: function(event) {
                                        if (win.isPasteKeyEvent(event)) {
                                            win.activePane = "preview"
                                            win.pasteIntoActivePane()
                                            event.accepted = true
                                        }
                                    }

                                    TapHandler {
                                        acceptedButtons: Qt.LeftButton
                                        grabPermissions: PointerHandler.ApprovesTakeOverByAnything
                                        onTapped: {
                                            win.activePane = "preview"
                                            win.previewCursorClickReset()
                                        }
                                    }

                                    TapHandler {
                                        acceptedButtons: Qt.RightButton
                                        onTapped: function(eventPoint) {
                                            win.activePane = "preview"
                                            contextMenu.activeIssue = { found: false }
                                            const pt = previewText.mapToItem(win.contentItem, eventPoint.position.x, eventPoint.position.y)
                                            contextMenu.openAt(pt.x, pt.y, win.width, win.height)
                                        }
                                    }

                                    HoverHandler {
                                        cursorShape: previewText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor
                                    }
                                }
                            }

                                // Drag-and-drop image overlay for the editable Preview pane.
                                DropArea {
                                    id: previewDropArea
                                    objectName: "previewDropArea"
                                    anchors.fill: previewFlick
                                    z: 10
                                    onDropped: function(drop) {
                                        if (!drop.hasUrls)
                                            return
                                        win.activePane = "preview"
                                        const pt = previewDropArea.mapToItem(previewText, drop.x, drop.y)
                                        const dropPos = previewText.positionAt(pt.x, pt.y)
                                        const maxW = Math.max(180, Math.floor(previewText.width - 56))
                                        const imgUrls = []
                                        for (let i = 0; i < drop.urls.length; ++i) {
                                            const urlStr = drop.urls[i].toString()
                                            if (backend.isImageFileUrl(urlStr))
                                                imgUrls.push(urlStr)
                                        }
                                        if (imgUrls.length === 0)
                                            return
                                        const targetPos = dropPos >= 0 ? dropPos : previewText.cursorPosition
                                        if (!backend.assetsDirectoryExists()) {
                                            backend.stashPendingDroppedUrls(imgUrls)
                                            win.pendingImagePane = "preview"
                                            win.pendingImagePos = targetPos
                                            win.pendingImageMaxW = maxW
                                            assetsDirDialog.open()
                                            return
                                        }
                                        for (let i = 0; i < imgUrls.length; ++i) {
                                            backend.attachImageIntoRichDocument(
                                                previewText.textDocument,
                                                imgUrls[i],
                                                targetPos,
                                                maxW)
                                        }
                                        previewText.forceActiveFocus()
                                    }
                                }

                                Rectangle {
                                    anchors.fill: previewFlick
                                    anchors.margins: 8
                                    z: 11
                                    visible: previewDropArea.containsDrag
                                    color: p.surfaceBg
                                    opacity: 0.9
                                    border.width: 2
                                    border.color: p.accent

                                    Text {
                                        anchors.centerIn: parent
                                        text: qsTr("[ DROP IMAGE TO INSERT ]")
                                        color: p.fgBright
                                        font.family: win.monoFont
                                        font.pixelSize: 13
                                        font.bold: true
                                        font.letterSpacing: 1
                                    }
                                }

                                MouseArea {
                                    anchors.fill: previewFlick
                                    z: 20
                                    acceptedButtons: Qt.NoButton
                                    onWheel: function(wheel) {
                                        win.applyWheelScroll(previewFlick, wheel)
                                    }
                                }
                            }
                        }
                    }
                    }
                }

                // === COLLAPSIBLE SPELL & GRAMMAR PANEL ===
                ProofreadPanel {
                    visible: win.proofPanelOpen
                    Layout.fillWidth: true
                    Layout.preferredHeight: 168
                    themeColors: win.p
                    fontFamily: win.monoFont
                    cornerRadius: theme.radius
                    onJumpToIssue: function(start, end) {
                        if (backend.viewMode === 2)
                            backend.viewMode = 1
                        editor.forceActiveFocus()
                        editor.select(start, end)
                        win.scrollCursorIntoView()
                    }
                    onApplySuggestion: function(start, end, replacement) {
                        win.applyProofFix(start, end, replacement)
                    }
                    onOpenDictionary: dictionaryDialog.open()
                    onCloseRequested: {
                        win.proofPanelOpen = false
                        editor.forceActiveFocus()
                    }
                }

                // === BOTTOM PIP-BOY STATUS FOOTER ===
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 32
                    color: p.surfaceBg

                    Rectangle {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 1
                        color: p.borderBright
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 12

                        Text {
                            visible: backend.statusMessage !== ""
                            text: backend.statusMessage
                            color: backend.statusIsError ? p.error : p.success
                            font.family: win.monoFont
                            font.pixelSize: 10
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        RowLayout {
                            visible: backend.statusMessage === ""
                            spacing: 12
                            Layout.fillWidth: true

                            Text {
                                text: qsTr("LN %1 : COL %2")
                                          .arg(win.formatPad(backend.cursorLine, 3))
                                          .arg(win.formatPad(backend.cursorColumn, 2))
                                color: p.fgBright
                                font.family: win.monoFont
                                font.pixelSize: 10
                                font.bold: true
                            }

                            Text {
                                text: qsTr("%Ln words", "", backend.wordCount)
                                color: p.fg
                                font.family: win.monoFont
                                font.pixelSize: 10
                            }

                            Text {
                                text: qsTr("%Ln lines", "", backend.lineCount)
                                color: p.fgDim
                                font.family: win.monoFont
                                font.pixelSize: 10
                            }

                            Text {
                                text: qsTr("%Ln chars", "", backend.charCount)
                                color: p.fgDim
                                font.family: win.monoFont
                                font.pixelSize: 10
                            }

                            Item { Layout.fillWidth: true }
                        }

                        // Live toggles on the right.
                        RowLayout {
                            spacing: 6

                            Rectangle {
                                visible: backend.updateManager.updateAvailable || backend.updateManager.restartRequired
                                Layout.preferredWidth: updateFooterText.implicitWidth + 8
                                Layout.preferredHeight: 24
                                color: updateFooterMouse.containsMouse ? p.codeBg : "transparent"
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Open update settings")

                                Text {
                                    id: updateFooterText
                                    objectName: "updateFooterLabel"
                                    anchors.centerIn: parent
                                    text: backend.updateManager.restartRequired
                                          ? qsTr("RESTART")
                                          : qsTr("UPD:%1").arg(backend.updateManager.commitsBehind)
                                    color: p.accent
                                    font.family: win.monoFont
                                    font.pixelSize: 10
                                    font.bold: true
                                }

                                MouseArea {
                                    id: updateFooterMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (backend.updateManager.restartRequired)
                                            win.requestGuardedAction("restart")
                                        else
                                            settingsDialog.open()
                                    }
                                }
                            }

                            Text {
                                visible: backend.updateManager.updateAvailable || backend.updateManager.restartRequired
                                text: "|"
                                color: p.border
                                font.family: win.monoFont
                                font.pixelSize: 10
                            }

                            Rectangle {
                                Layout.preferredWidth: proofFooterText.implicitWidth + 8
                                Layout.preferredHeight: 24
                                color: proofFooterMouse.containsMouse ? p.codeBg : "transparent"
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Toggle proofread panel")

                                Text {
                                    id: proofFooterText
                                    objectName: "proofFooterLabel"
                                    anchors.centerIn: parent
                                    text: (!backend.spellCheckEnabled && !backend.grammarCheckEnabled)
                                          ? qsTr("PROOF:OFF")
                                          : (backend.proofIssueCount > 0
                                             ? qsTr("PROOF:%1").arg(backend.proofIssueCount)
                                             : qsTr("PROOF:OK"))
                                    color: (!backend.spellCheckEnabled && !backend.grammarCheckEnabled)
                                           ? p.fgDim
                                           : (backend.proofIssueCount > 0 ? p.warning : p.success)
                                    font.family: win.monoFont
                                    font.pixelSize: 10
                                    font.bold: true
                                }

                                MouseArea {
                                    id: proofFooterMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: win.proofPanelOpen = !win.proofPanelOpen
                                }
                            }

                            Text { text: "|"; color: p.border; font.family: win.monoFont; font.pixelSize: 10 }

                            Rectangle {
                                Layout.preferredWidth: autoFooterText.implicitWidth + 8
                                Layout.preferredHeight: 24
                                color: autoFooterMouse.containsMouse ? p.codeBg : "transparent"
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Open autosave settings")

                                Text {
                                    id: autoFooterText
                                    objectName: "autosaveFooterLabel"
                                    anchors.centerIn: parent
                                    text: backend.autosaveEnabled
                                          ? qsTr("AUTO:%1S").arg(backend.autosaveDelaySeconds)
                                          : qsTr("AUTO:OFF")
                                    color: backend.autosaveEnabled ? p.fgBright : p.fgDim
                                    font.family: win.monoFont
                                    font.pixelSize: 10
                                    font.bold: true
                                }

                                MouseArea {
                                    id: autoFooterMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: settingsDialog.open()
                                }
                            }

                            Text { text: "|"; color: p.border; font.family: win.monoFont; font.pixelSize: 10 }

                            Rectangle {
                                Layout.preferredWidth: syncFooterText.implicitWidth + 8
                                Layout.preferredHeight: 24
                                color: syncFooterMouse.containsMouse ? p.codeBg : "transparent"
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Toggle scroll sync")

                                Text {
                                    id: syncFooterText
                                    anchors.centerIn: parent
                                    text: qsTr("SYNC")
                                    color: backend.scrollSyncEnabled ? p.fgBright : p.fgDim
                                    font.family: win.monoFont
                                    font.pixelSize: 10
                                    font.bold: true
                                }

                                MouseArea {
                                    id: syncFooterMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.scrollSyncEnabled = !backend.scrollSyncEnabled
                                }
                            }

                            Text { text: "|"; color: p.border; font.family: win.monoFont; font.pixelSize: 10 }

                            Rectangle {
                                Layout.preferredWidth: crtFooterText.implicitWidth + 8
                                Layout.preferredHeight: 24
                                color: crtFooterMouse.containsMouse ? p.codeBg : "transparent"
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Toggle CRT scanlines")

                                Text {
                                    id: crtFooterText
                                    anchors.centerIn: parent
                                    text: backend.scanlinesEnabled ? qsTr("CRT:ON") : qsTr("CRT:OFF")
                                    color: backend.scanlinesEnabled ? p.fgBright : p.fgDim
                                    font.family: win.monoFont
                                    font.pixelSize: 10
                                    font.bold: true
                                }

                                MouseArea {
                                    id: crtFooterMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.scanlinesEnabled = !backend.scanlinesEnabled
                                }
                            }

                            Text { text: "|"; color: p.border; font.family: win.monoFont; font.pixelSize: 10 }

                            Rectangle {
                                Layout.preferredWidth: zoomFooterText.implicitWidth + 8
                                Layout.preferredHeight: 24
                                color: zoomFooterMouse.containsMouse ? p.codeBg : "transparent"
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Reset text size")

                                Text {
                                    id: zoomFooterText
                                    anchors.centerIn: parent
                                    text: "%1PX".arg(backend.fontSize)
                                    color: p.fg
                                    font.family: win.monoFont
                                    font.pixelSize: 10
                                    font.bold: true
                                }

                                MouseArea {
                                    id: zoomFooterMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.zoomReset()
                                }
                            }

                            Text { text: "|"; color: p.border; font.family: win.monoFont; font.pixelSize: 10 }

                            Rectangle {
                                objectName: "paletteButton"
                                implicitWidth: Math.max(24, palText.implicitWidth + 14)
                                implicitHeight: 24
                                color: palMouse.containsMouse ? p.fg : p.codeBg
                                border.color: p.borderBright
                                border.width: 1
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Cycle phosphor palette")

                                Text {
                                    id: palText
                                    anchors.centerIn: parent
                                    text: backend.paletteLabel
                                    color: palMouse.containsMouse ? p.screenBg : p.fgBright
                                    font.family: win.monoFont
                                    font.pixelSize: 9
                                    font.bold: true
                                    font.letterSpacing: 0.8
                                }

                                MouseArea {
                                    id: palMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.cyclePalette()
                                }
                            }
                        }
                    }
                }
            }

            // Subtle non-interactive CRT scanline overlay.
            PipScanlines {
                anchors.fill: parent
                active: backend.scanlinesEnabled
                lightMode: p.light
            }
        }
    }

    // === RIGHT-CLICK MARKDOWN ICON CONTEXT MENU ===
    MarkdownIconMenu {
        id: contextMenu
        themeColors: win.p
        fontFamily: win.monoFont
        cornerRadius: theme.radius
        canUndo: win.activePane === "preview" && backend.viewMode !== 0 ? previewText.canUndo : editor.canUndo
        canRedo: win.activePane === "preview" && backend.viewMode !== 0 ? previewText.canRedo : editor.canRedo
        hasSelection: win.activePane === "preview" && backend.viewMode !== 0
                      ? (previewText.selectionStart !== previewText.selectionEnd)
                      : (editor.selectionStart !== editor.selectionEnd)
        rightToLeft: win.rightToLeft
        onFormatTriggered: function(action) {
            win.applyFormat(action)
        }
        onEditTriggered: function(action) {
            win.handleEditAction(action)
        }
        onSuggestionTriggered: function(start, end, replacement) {
            win.applyProofFix(start, end, replacement)
        }
        onAddToDictionaryTriggered: function(word) {
            backend.addWordToDictionary(word)
        }
        onIgnoreWordTriggered: function(word) {
            backend.ignoreWordForSession(word)
        }
    }

    // === HELP / SHORTCUTS OVERLAY ===
    PipHelpDialog {
        id: helpDialog
        themeColors: win.p
        fontFamily: win.monoFont
        cornerRadius: theme.radius
        rightToLeft: win.rightToLeft
    }

    // === SYSTEM SETTINGS OVERLAY ===
    PipSettingsDialog {
        id: settingsDialog
        themeColors: win.p
        fontFamily: win.monoFont
        cornerRadius: theme.radius
        rightToLeft: win.rightToLeft
        onOpenDictionaryRequested: dictionaryDialog.open()
        onRestartRequested: win.requestGuardedAction("restart")
    }

    // === USER DICTIONARY MANAGER ===
    PipDictionaryDialog {
        id: dictionaryDialog
        themeColors: win.p
        fontFamily: win.monoFont
        cornerRadius: theme.radius
        rightToLeft: win.rightToLeft
    }

    // === GIT COMMIT & PUSH DIALOG ===
    PipGitCommitDialog {
        id: gitCommitDialog
        themeColors: win.p
        fontFamily: win.monoFont
        cornerRadius: theme.radius
        rightToLeft: win.rightToLeft
        repoName: backend.folderManager.gitRepoName
        branchName: backend.folderManager.gitBranch
        dirtyCount: backend.folderManager.gitDirtyCount
        aheadCount: backend.folderManager.gitAhead
        onCommitAndPushRequested: function(message) {
            backend.folderManager.gitCommitAndPush(message)
        }
        onPushOnlyRequested: backend.folderManager.gitPushOnly()
    }

    // === MISSING ASSETS FOLDER PROMPT ===
    PipAssetsDirDialog {
        id: assetsDirDialog
        themeColors: win.p
        fontFamily: win.monoFont
        cornerRadius: theme.radius
        rightToLeft: win.rightToLeft
        onDirectoryConfirmed: function() {
            if (win.pendingImagePane === "preview" && backend.viewMode !== 0) {
                previewText.forceActiveFocus()
                backend.commitPendingImageIntoRichDocument(
                    previewText.textDocument, win.pendingImagePos, win.pendingImageMaxW)
                return
            }
            const res = backend.commitPendingImageForEditor()
            if (res && res.ok && res.markdown !== undefined)
                win.insertEditorMarkdownAt(win.pendingImagePos, win.pendingImagePos, res.markdown)
        }
        onCancelled: backend.clearPendingImage()
    }

    // === UNSAVED CHANGES GUARD ===
    PipUnsavedDialog {
        id: unsavedDialog
        onOpened: backend.setAutosavePaused(true)
        onClosed: backend.setAutosavePaused(false)
        themeColors: win.p
        fontFamily: win.monoFont
        cornerRadius: theme.radius
        fileName: backend.fileName
        rightToLeft: win.rightToLeft
        onSaveRequested: {
            backend.save()
        }
        onDiscardRequested: {
            var next = win.pendingAction
            if (next === "quit") {
                win.pendingAction = "quit_confirmed"
                Qt.quit()
            } else {
                win.runPendingAction(next)
            }
        }
        onCancelRequested: {
            win.pendingAction = ""
        }
    }
}
