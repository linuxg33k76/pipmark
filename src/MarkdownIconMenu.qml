import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Right-click Pip-Boy icon palette containing every Markdown formatting option
// plus standard edit actions, with a live hover readout bar showing the name,
// Markdown syntax, and shortcut key.
Popup {
    id: root
    objectName: "markdownIconMenu"
    modal: false
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    required property var themeColors
    property string fontFamily: "monospace"
    property int cornerRadius: 0
    property bool canUndo: false
    property bool canRedo: false
    property bool hasSelection: false
    property bool rightToLeft: false
    property var activeIssue: ({ found: false })

    signal formatTriggered(string action)
    signal editTriggered(string action)
    signal suggestionTriggered(int start, int end, string replacement)
    signal addToDictionaryTriggered(string word)
    signal ignoreWordTriggered(string word)

    property string hoveredLabel: qsTr("SELECT MARKDOWN ACTION")
    property string hoveredSyntax: ""
    property string hoveredShortcut: ""
    property int focusIndex: -1

    readonly property var mdActions: [
        { id: "h1",        label: qsTr("Heading 1"),       syntax: "# title",       shortcut: "" },
        { id: "h2",        label: qsTr("Heading 2"),       syntax: "## title",      shortcut: "" },
        { id: "h3",        label: qsTr("Heading 3"),       syntax: "### title",     shortcut: "" },
        { id: "bold",      label: qsTr("Bold"),            syntax: "**text**",      shortcut: "Ctrl+B" },
        { id: "italic",    label: qsTr("Italic"),          syntax: "*text*",        shortcut: "Ctrl+I" },
        { id: "strike",    label: qsTr("Strikethrough"),   syntax: "~~text~~",      shortcut: "Ctrl+Shift+X" },
        { id: "highlight", label: qsTr("Highlight"),       syntax: "==text==",      shortcut: "" },
        { id: "code",      label: qsTr("Inline Code"),     syntax: "`code`",        shortcut: "Ctrl+`" },
        { id: "quote",     label: qsTr("Blockquote"),      syntax: "> quote",       shortcut: "" },
        { id: "bullet",    label: qsTr("Bullet List"),     syntax: "- item",        shortcut: "" },
        { id: "number",    label: qsTr("Numbered List"),   syntax: "1. item",       shortcut: "" },
        { id: "task",      label: qsTr("Task Checklist"),  syntax: "- [ ] task",    shortcut: "" },
        { id: "codeblock", label: qsTr("Code Block"),      syntax: "```sh ... ```", shortcut: "" },
        { id: "rule",      label: qsTr("Horizontal Rule"), syntax: "---",           shortcut: "" },
        { id: "link",      label: qsTr("Insert Link"),     syntax: "[label](url)",  shortcut: "Ctrl+K" },
        { id: "image",     label: qsTr("Insert Image"),    syntax: "![alt](src)",   shortcut: "" },
        { id: "table",     label: qsTr("Insert Table"),    syntax: "| A | B |",     shortcut: "" },
        { id: "footnote",  label: qsTr("Footnote"),        syntax: "[^1]",          shortcut: "" }
    ]

    readonly property var editActions: [
        { id: "undo",      label: qsTr("Undo"),       shortcut: "Ctrl+Z",       enabled: root.canUndo },
        { id: "redo",      label: qsTr("Redo"),       shortcut: "Ctrl+Shift+Z", enabled: root.canRedo },
        { id: "cut",       label: qsTr("Cut"),        shortcut: "Ctrl+X",       enabled: root.hasSelection },
        { id: "copy",      label: qsTr("Copy"),       shortcut: "Ctrl+C",       enabled: root.hasSelection },
        { id: "paste",     label: qsTr("Paste"),      shortcut: "Ctrl+V",       enabled: true },
        { id: "selectall", label: qsTr("Select All"), shortcut: "Ctrl+A",       enabled: true }
    ]

    readonly property int totalActions: mdActions.length + editActions.length

    function updateReadoutForIndex(idx) {
        if (idx >= 0 && idx < mdActions.length) {
            const m = mdActions[idx]
            hoveredLabel = m.label.toUpperCase()
            hoveredSyntax = m.syntax
            hoveredShortcut = m.shortcut
        } else if (idx >= mdActions.length && idx < totalActions) {
            const e = editActions[idx - mdActions.length]
            hoveredLabel = e.label.toUpperCase()
            hoveredSyntax = ""
            hoveredShortcut = e.shortcut
        } else {
            hoveredLabel = qsTr("SELECT MARKDOWN ACTION")
            hoveredSyntax = ""
            hoveredShortcut = ""
        }
    }

    function moveFocus(delta) {
        let next = focusIndex < 0 ? 0 : focusIndex + delta
        if (next < 0)
            next = totalActions - 1
        else if (next >= totalActions)
            next = 0
        focusIndex = next
        updateReadoutForIndex(focusIndex)
    }

    function activateFocused() {
        if (focusIndex >= 0 && focusIndex < mdActions.length) {
            const id = mdActions[focusIndex].id
            root.close()
            root.formatTriggered(id)
        } else if (focusIndex >= mdActions.length && focusIndex < totalActions) {
            const e = editActions[focusIndex - mdActions.length]
            if (e.enabled) {
                root.close()
                root.editTriggered(e.id)
            }
        }
    }

    function openAt(px, py, maxWidth, maxHeight, selectFirst) {
        const menuW = contentItem.implicitWidth
        const menuH = contentItem.implicitHeight
        const clampedX = Math.max(8, Math.min(px, maxWidth - menuW - 8))
        const clampedY = Math.max(8, Math.min(py, maxHeight - menuH - 8))
        x = clampedX
        y = clampedY
        focusIndex = selectFirst ? 0 : -1
        updateReadoutForIndex(focusIndex)
        open()
        body.forceActiveFocus()
    }

    background: Rectangle {
        color: root.themeColors.surfaceBg
        border.color: root.themeColors.borderBright
        border.width: 2
        radius: Math.min(4, root.cornerRadius)
    }

    contentItem: Item {
        id: body
        focus: true
        implicitWidth: 288
        implicitHeight: layout.implicitHeight + 2
        LayoutMirroring.enabled: root.rightToLeft
        LayoutMirroring.childrenInherit: true

        Keys.onLeftPressed: root.moveFocus(root.rightToLeft ? 1 : -1)
        Keys.onRightPressed: root.moveFocus(root.rightToLeft ? -1 : 1)
        Keys.onUpPressed: root.moveFocus(-6)
        Keys.onDownPressed: root.moveFocus(6)
        Keys.onReturnPressed: root.activateFocused()
        Keys.onEnterPressed: root.activateFocused()
        Keys.onSpacePressed: root.activateFocused()

        ColumnLayout {
            id: layout
            anchors.fill: parent
            anchors.margins: 1
            spacing: 0

            // Header strip.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 24
                color: root.themeColors.fg

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 6

                    Text {
                        text: qsTr("[ MD TOOLKIT ]")
                        color: root.themeColors.screenBg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                        font.bold: true
                        font.letterSpacing: 1
                        Layout.fillWidth: true
                    }

                    Text {
                        text: "ESC"
                        color: root.themeColors.screenBg
                        font.family: root.fontFamily
                        font.pixelSize: 9
                        font.bold: true
                        opacity: 0.78
                    }
                }
            }

            // Contextual Spelling / Grammar Quick-Fix section (only shown when
            // right-clicking directly on a flagged word or phrase).
            Rectangle {
                id: proofSection
                objectName: "contextProofSection"
                visible: Boolean(root.activeIssue && root.activeIssue.found)
                Layout.fillWidth: true
                Layout.preferredHeight: proofCol.implicitHeight + 12
                color: root.themeColors.codeBg

                readonly property bool isSpell: Boolean(root.activeIssue && root.activeIssue.kind === "spelling")
                readonly property color badgeColor: isSpell
                    ? root.themeColors.error
                    : root.themeColors.warning

                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: root.themeColors.borderBright
                }

                ColumnLayout {
                    id: proofCol
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Text {
                            text: proofSection.isSpell ? qsTr("[ SPELL ]") : qsTr("[ GRAMMAR ]")
                            color: proofSection.badgeColor
                            font.family: root.fontFamily
                            font.pixelSize: 9
                            font.bold: true
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.activeIssue && root.activeIssue.found ? root.activeIssue.message : ""
                            color: root.themeColors.fgBright
                            font.family: root.fontFamily
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 4

                        Repeater {
                            model: root.activeIssue && root.activeIssue.found
                                   ? (root.activeIssue.suggestions || []).slice(0, 4)
                                   : []
                            delegate: PipButton {
                                required property string modelData
                                objectName: "proofSuggestion_" + modelData
                                text: modelData
                                implicitHeight: 24
                                fgColor: root.themeColors.fgBright
                                bgColor: root.themeColors.screenBg
                                activeBg: root.themeColors.fg
                                activeFg: root.themeColors.screenBg
                                borderColor: root.themeColors.borderBright
                                cornerRadius: root.cornerRadius
                                fontFamily: root.fontFamily
                                fontSize: 10
                                onClicked: {
                                    const s = root.activeIssue.start
                                    const e = root.activeIssue.end
                                    root.close()
                                    root.suggestionTriggered(s, e, modelData)
                                }
                            }
                        }
                    }

                    RowLayout {
                        visible: proofSection.isSpell
                        Layout.fillWidth: true
                        spacing: 6

                        PipButton {
                            objectName: "contextAddToDictButton"
                            text: qsTr("+ DICTIONARY")
                            implicitHeight: 24
                            fgColor: root.themeColors.accent
                            bgColor: root.themeColors.screenBg
                            activeBg: root.themeColors.accent
                            activeFg: root.themeColors.accentFg
                            borderColor: root.themeColors.accent
                            cornerRadius: root.cornerRadius
                            fontFamily: root.fontFamily
                            fontSize: 9
                            onClicked: {
                                const w = root.activeIssue.word
                                root.close()
                                root.addToDictionaryTriggered(w)
                            }
                        }

                        PipButton {
                            objectName: "contextIgnoreWordButton"
                            text: qsTr("IGNORE")
                            implicitHeight: 24
                            fgColor: root.themeColors.fg
                            bgColor: root.themeColors.screenBg
                            activeBg: root.themeColors.fg
                            activeFg: root.themeColors.screenBg
                            borderColor: root.themeColors.border
                            cornerRadius: root.cornerRadius
                            fontFamily: root.fontFamily
                            fontSize: 9
                            onClicked: {
                                const w = root.activeIssue.word
                                root.close()
                                root.ignoreWordTriggered(w)
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }
                }
            }

            // 6 x 3 Markdown Icon Grid.
            GridLayout {
                Layout.fillWidth: true
                Layout.margins: 8
                columns: 6
                columnSpacing: 4
                rowSpacing: 4

                Repeater {
                    model: root.mdActions
                    delegate: Rectangle {
                        id: tile
                        required property int index
                        required property var modelData
                        objectName: "mdAction_" + modelData.id
                        Layout.preferredWidth: 42
                        Layout.preferredHeight: 38
                        radius: Math.min(2, root.cornerRadius)
                        readonly property bool active: tileMouse.containsMouse || root.focusIndex === index
                        color: active ? root.themeColors.fg : root.themeColors.screenBg
                        border.color: active ? root.themeColors.fgBright : root.themeColors.border
                        border.width: root.focusIndex === index ? 2 : 1

                        Accessible.role: Accessible.Button
                        Accessible.name: tile.modelData.label

                        MdIcon {
                            anchors.centerIn: parent
                            width: 22
                            height: 22
                            iconName: tile.modelData.id
                            color: tile.active ? root.themeColors.screenBg : root.themeColors.fgBright
                            strokeWidth: 1.75
                        }

                        MouseArea {
                            id: tileMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onEntered: {
                                root.focusIndex = tile.index
                                root.hoveredLabel = tile.modelData.label.toUpperCase()
                                root.hoveredSyntax = tile.modelData.syntax
                                root.hoveredShortcut = tile.modelData.shortcut
                            }
                            onClicked: {
                                var actionId = tile.modelData.id
                                root.close()
                                root.formatTriggered(actionId)
                            }
                        }
                    }
                }
            }

            // Hairline separator.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                color: root.themeColors.border
            }

            // Edit Actions icon row.
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 8
                Layout.topMargin: 6
                Layout.bottomMargin: 6
                spacing: 4

                Repeater {
                    model: root.editActions
                    delegate: Rectangle {
                        id: editTile
                        required property int index
                        required property var modelData
                        objectName: "editAction_" + modelData.id
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        radius: Math.min(2, root.cornerRadius)
                        readonly property int combinedIndex: root.mdActions.length + index
                        readonly property bool active: editTile.modelData.enabled && (editMouse.containsMouse || root.focusIndex === combinedIndex)
                        color: active ? root.themeColors.accent : root.themeColors.codeBg
                        border.color: active ? root.themeColors.accent : root.themeColors.border
                        border.width: root.focusIndex === combinedIndex ? 2 : 1
                        opacity: editTile.modelData.enabled ? 1.0 : 0.42

                        Accessible.role: Accessible.Button
                        Accessible.name: editTile.modelData.label

                        MdIcon {
                            anchors.centerIn: parent
                            width: 17
                            height: 17
                            iconName: editTile.modelData.id
                            color: editTile.active ? root.themeColors.accentFg : root.themeColors.fg
                            strokeWidth: 1.7
                        }

                        MouseArea {
                            id: editMouse
                            anchors.fill: parent
                            enabled: editTile.modelData.enabled
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onEntered: {
                                root.focusIndex = editTile.combinedIndex
                                root.updateReadoutForIndex(editTile.combinedIndex)
                            }
                            onClicked: {
                                var actionId = editTile.modelData.id
                                root.close()
                                root.editTriggered(actionId)
                            }
                        }
                    }
                }
            }

            // Live hover readout strip.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 28
                color: root.themeColors.codeBg
                border.color: root.themeColors.border
                border.width: 0

                Rectangle {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: root.themeColors.border
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 6

                    Text {
                        text: root.hoveredLabel
                        color: root.themeColors.fgBright
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Text {
                        visible: root.hoveredSyntax !== ""
                        text: root.hoveredSyntax
                        color: root.themeColors.accent
                        font.family: root.fontFamily
                        font.pixelSize: 10
                    }

                    Text {
                        visible: root.hoveredShortcut !== ""
                        text: root.hoveredShortcut
                        color: root.themeColors.fgDim
                        font.family: root.fontFamily
                        font.pixelSize: 9
                    }
                }
            }
        }
    }
}
