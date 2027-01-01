import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Pip-Boy styled system settings overlay (Ctrl+,) for autosave delay and
// editor/CRT preferences.
Popup {
    id: root
    objectName: "settingsDialog"
    modal: true
    focus: true
    padding: 0
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.72)
    }

    required property var themeColors
    property string fontFamily: "monospace"
    property int cornerRadius: 0
    property bool rightToLeft: false

    signal openDictionaryRequested()
    signal restartRequested()

    enter: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 140; easing.type: Easing.OutCubic }
    }

    readonly property var delayPresets: [3, 5, 10, 30, 60]
    readonly property var scrollPresets: [0.5, 1.0, 1.5, 2.0, 3.0, 5.0]
    property string saveDirError: ""

    function formatSpeed(val) {
        return Number(val).toFixed(1)
    }

    function applyDelayText() {
        const parsed = parseInt(delayInput.text, 10)
        if (!isNaN(parsed))
            backend.autosaveDelaySeconds = parsed
        delayInput.text = String(backend.autosaveDelaySeconds)
    }

    function applyScrollSpeedText() {
        const raw = scrollSpeedInput.text.replace(/x$/i, "").trim()
        const parsed = parseFloat(raw)
        if (!isNaN(parsed))
            backend.scrollSpeed = parsed
        scrollSpeedInput.text = root.formatSpeed(backend.scrollSpeed)
    }

    function applyDefaultSaveDirText() {
        const res = backend.validateAndSetDefaultSaveDir(defaultSaveDirInput.text)
        if (res && res.ok) {
            saveDirError = ""
            defaultSaveDirInput.text = backend.defaultSaveDirDisplay
            return true
        }
        saveDirError = (res && res.error) ? res.error : qsTr("Could not create folder: %1").arg(defaultSaveDirInput.text)
        return false
    }

    onOpened: {
        delayInput.text = String(backend.autosaveDelaySeconds)
        scrollSpeedInput.text = root.formatSpeed(backend.scrollSpeed)
        defaultSaveDirInput.text = backend.defaultSaveDirDisplay
        saveDirError = ""
        delayInput.forceActiveFocus()
        delayInput.selectAll()
    }

    Connections {
        target: backend
        function onSettingsChanged() {
            if (!delayInput.activeFocus)
                delayInput.text = String(backend.autosaveDelaySeconds)
            if (!scrollSpeedInput.activeFocus)
                scrollSpeedInput.text = root.formatSpeed(backend.scrollSpeed)
            if (!defaultSaveDirInput.activeFocus)
                defaultSaveDirInput.text = backend.defaultSaveDirDisplay
        }
    }

    background: Rectangle {
        color: root.themeColors.surfaceBg
        border.color: root.themeColors.borderBright
        border.width: 2
        radius: Math.min(4, root.cornerRadius)
    }

    contentItem: Item {
        implicitWidth: 496
        implicitHeight: Math.min(headerBar.implicitHeight + bodyContent.implicitHeight + 16 + footerBar.implicitHeight,
                                 Overlay.overlay ? Math.max(260, Overlay.overlay.height - 16) : 730)
        LayoutMirroring.enabled: root.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            id: layout
            anchors.fill: parent
            anchors.margins: 1
            spacing: 0

            // Header strip.
            Rectangle {
                id: headerBar
                Layout.fillWidth: true
                Layout.preferredHeight: 30
                implicitHeight: 30
                color: root.themeColors.fg

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12

                    Text {
                        text: qsTr("[ PIP-MARK 3000 // SYSTEM CONFIG ]")
                        color: root.themeColors.screenBg
                        font.family: root.fontFamily
                        font.pixelSize: 12
                        font.bold: true
                        font.letterSpacing: 1
                        Layout.fillWidth: true
                    }

                    Text {
                        text: qsTr("ESC TO CLOSE")
                        color: root.themeColors.screenBg
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        font.bold: true
                        opacity: 0.8
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                Flickable {
                    id: settingsFlick
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: settingsScrollBar.left
                    anchors.rightMargin: 8
                    clip: true
                    contentWidth: width
                    contentHeight: bodyContent.implicitHeight + 16
                    boundsBehavior: Flickable.StopAtBounds

                    ColumnLayout {
                        id: bodyContent
                        x: 16
                        y: 8
                        width: parent.width - 20
                        spacing: 4

                // --- Autosave section ---
                Text {
                    text: qsTr("AUTOSAVE")
                    color: root.themeColors.accent
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.2
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Enable automatic saving for open files")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }

                    PipButton {
                        objectName: "autosaveToggleButton"
                        text: backend.autosaveEnabled ? qsTr("ON") : qsTr("OFF")
                        active: backend.autosaveEnabled
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.autosaveEnabled = !backend.autosaveEnabled
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    opacity: backend.autosaveEnabled ? 1.0 : 0.45

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Autosave delay (seconds)")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }

                    PipButton {
                        text: "−"
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.border
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            backend.autosaveDelaySeconds = backend.autosaveDelaySeconds - 1
                            delayInput.text = String(backend.autosaveDelaySeconds)
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 58
                        Layout.preferredHeight: 26
                        color: root.themeColors.screenBg
                        border.color: delayInput.activeFocus ? root.themeColors.borderBright : root.themeColors.border
                        border.width: 1

                        TextInput {
                            id: delayInput
                            objectName: "autosaveDelayInput"
                            Accessible.role: Accessible.EditableText
                            Accessible.name: qsTr("Autosave delay in seconds")
                            anchors.fill: parent
                            horizontalAlignment: TextInput.AlignHCenter
                            verticalAlignment: TextInput.AlignVCenter
                            color: root.themeColors.fgBright
                            selectionColor: root.themeColors.selectionBg
                            selectedTextColor: root.themeColors.fgBright
                            font.family: root.fontFamily
                            font.pixelSize: 12
                            font.bold: true
                            validator: IntValidator { bottom: 1; top: 300 }
                            onEditingFinished: root.applyDelayText()
                            Keys.onReturnPressed: root.applyDelayText()
                        }
                    }

                    PipButton {
                        text: "+"
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.border
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            backend.autosaveDelaySeconds = backend.autosaveDelaySeconds + 1
                            delayInput.text = String(backend.autosaveDelaySeconds)
                        }
                    }
                }

                // Quick preset delay chips.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    opacity: backend.autosaveEnabled ? 1.0 : 0.45

                    Text {
                        text: qsTr("PRESETS:")
                        color: root.themeColors.fgDim
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        Layout.fillWidth: true
                    }

                    Repeater {
                        model: root.delayPresets
                        delegate: PipButton {
                            required property int modelData
                            objectName: "autosavePreset_" + modelData
                            text: "%1s".arg(modelData)
                            active: backend.autosaveDelaySeconds === modelData
                            fgColor: root.themeColors.fg
                            bgColor: root.themeColors.screenBg
                            activeBg: root.themeColors.accent
                            activeFg: root.themeColors.accentFg
                            borderColor: root.themeColors.border
                            cornerRadius: root.cornerRadius
                            fontFamily: root.fontFamily
                            onClicked: {
                                backend.autosaveDelaySeconds = modelData
                                delayInput.text = String(modelData)
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Saves automatically after you pause typing (files with a saved path only).")
                    color: root.themeColors.fgDim
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: root.themeColors.border
                }

                // --- Storage section ---
                Text {
                    text: qsTr("STORAGE")
                    color: root.themeColors.accent
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.2
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Default save folder")
                    color: root.themeColors.fg
                    font.family: root.fontFamily
                    font.pixelSize: 11
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 28
                        color: root.themeColors.screenBg
                        border.color: root.saveDirError !== ""
                                      ? root.themeColors.error
                                      : (defaultSaveDirInput.activeFocus ? root.themeColors.borderBright : root.themeColors.border)
                        border.width: 1

                        TextInput {
                            id: defaultSaveDirInput
                            objectName: "defaultSaveDirInput"
                            Accessible.role: Accessible.EditableText
                            Accessible.name: qsTr("Default save folder")
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: root.themeColors.fgBright
                            selectionColor: root.themeColors.selectionBg
                            selectedTextColor: root.themeColors.fgBright
                            font.family: root.fontFamily
                            font.pixelSize: 11
                            clip: true
                            onTextChanged: {
                                if (root.saveDirError !== "")
                                    root.saveDirError = ""
                            }
                            onEditingFinished: root.applyDefaultSaveDirText()
                            Keys.onReturnPressed: root.applyDefaultSaveDirText()
                        }
                    }

                    PipButton {
                        objectName: "browseSaveDirButton"
                        text: qsTr("BROWSE")
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            root.saveDirError = ""
                            backend.requestChooseSaveDir()
                        }
                    }

                    PipButton {
                        objectName: "resetSaveDirButton"
                        text: qsTr("RESET")
                        fgColor: root.themeColors.fgDim
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.accent
                        activeFg: root.themeColors.accentFg
                        borderColor: root.themeColors.border
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            root.saveDirError = ""
                            backend.resetDefaultSaveDir()
                            defaultSaveDirInput.text = backend.defaultSaveDirDisplay
                        }
                    }
                }

                Text {
                    id: defaultSaveDirErrorLabel
                    objectName: "defaultSaveDirErrorLabel"
                    visible: root.saveDirError !== ""
                    Layout.fillWidth: true
                    text: root.saveDirError
                    color: root.themeColors.error
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    font.bold: true
                    wrapMode: Text.Wrap
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Used for Save As, Open, and unsaved document assets (defaults to ~/PipMark3000).")
                    color: root.themeColors.fgDim
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: root.themeColors.border
                }

                // --- Proofreading section ---
                Text {
                    text: qsTr("PROOFREADING")
                    color: root.themeColors.accent
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.2
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Spell checking")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                    }

                    PipButton {
                        text: backend.spellCheckEnabled ? qsTr("ON") : qsTr("OFF")
                        active: backend.spellCheckEnabled
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.spellCheckEnabled = !backend.spellCheckEnabled
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Grammar checking")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                    }

                    PipButton {
                        text: backend.grammarCheckEnabled ? qsTr("ON") : qsTr("OFF")
                        active: backend.grammarCheckEnabled
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.grammarCheckEnabled = !backend.grammarCheckEnabled
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("User dictionary")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                    }

                    PipButton {
                        text: qsTr("MANAGE (%1)").arg(backend.userDictionaryCount)
                        fgColor: root.themeColors.accent
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.accent
                        activeFg: root.themeColors.accentFg
                        borderColor: root.themeColors.accent
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            root.close()
                            root.openDictionaryRequested()
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: root.themeColors.border
                }

                // --- Display section ---
                Text {
                    text: qsTr("TERMINAL DISPLAY")
                    color: root.themeColors.accent
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.2
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Phosphor palette")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                    }

                    PipButton {
                        text: backend.paletteLabel
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.cyclePalette()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("CRT scanline overlay")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                    }

                    PipButton {
                        text: backend.scanlinesEnabled ? qsTr("ON") : qsTr("OFF")
                        active: backend.scanlinesEnabled
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.scanlinesEnabled = !backend.scanlinesEnabled
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Split view scroll sync")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                    }

                    PipButton {
                        text: backend.scrollSyncEnabled ? qsTr("ON") : qsTr("OFF")
                        active: backend.scrollSyncEnabled
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.scrollSyncEnabled = !backend.scrollSyncEnabled
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Scroll speed (0.5x–5.0x)")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                    }

                    PipButton {
                        text: "−"
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.border
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            backend.scrollSpeed = backend.scrollSpeed - 0.5
                            scrollSpeedInput.text = root.formatSpeed(backend.scrollSpeed)
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 58
                        Layout.preferredHeight: 26
                        color: root.themeColors.screenBg
                        border.color: scrollSpeedInput.activeFocus ? root.themeColors.borderBright : root.themeColors.border
                        border.width: 1

                        TextInput {
                            id: scrollSpeedInput
                            objectName: "scrollSpeedInput"
                            Accessible.role: Accessible.EditableText
                            Accessible.name: qsTr("Scroll speed multiplier")
                            anchors.fill: parent
                            horizontalAlignment: TextInput.AlignHCenter
                            verticalAlignment: TextInput.AlignVCenter
                            color: root.themeColors.fgBright
                            selectionColor: root.themeColors.selectionBg
                            selectedTextColor: root.themeColors.fgBright
                            font.family: root.fontFamily
                            font.pixelSize: 12
                            font.bold: true
                            validator: DoubleValidator { bottom: 0.5; top: 5.0; decimals: 1; notation: DoubleValidator.StandardNotation }
                            onEditingFinished: root.applyScrollSpeedText()
                            Keys.onReturnPressed: root.applyScrollSpeedText()
                        }
                    }

                    PipButton {
                        text: "+"
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.border
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            backend.scrollSpeed = backend.scrollSpeed + 0.5
                            scrollSpeedInput.text = root.formatSpeed(backend.scrollSpeed)
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: qsTr("PRESETS:")
                        color: root.themeColors.fgDim
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        Layout.fillWidth: true
                    }

                    Repeater {
                        model: root.scrollPresets
                        delegate: PipButton {
                            required property real modelData
                            objectName: "scrollSpeedPreset_" + modelData.toFixed(1)
                            text: "%1x".arg(modelData.toFixed(1))
                            active: Math.abs(backend.scrollSpeed - modelData) < 0.01
                            fgColor: root.themeColors.fg
                            bgColor: root.themeColors.screenBg
                            activeBg: root.themeColors.accent
                            activeFg: root.themeColors.accentFg
                            borderColor: root.themeColors.border
                            cornerRadius: root.cornerRadius
                            fontFamily: root.fontFamily
                            fontSize: 10
                            implicitWidth: 44
                            onClicked: {
                                backend.scrollSpeed = modelData
                                scrollSpeedInput.text = root.formatSpeed(modelData)
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Reduced motion")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                    }

                    PipButton {
                        objectName: "reducedMotionToggleButton"
                        text: backend.reducedMotion ? qsTr("ON") : qsTr("OFF")
                        active: backend.reducedMotion
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.reducedMotion = !backend.reducedMotion
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Load demo page on startup")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }

                    PipButton {
                        objectName: "loadDemoToggleButton"
                        text: backend.loadDemoOnStartup ? qsTr("ON") : qsTr("OFF")
                        active: backend.loadDemoOnStartup
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.loadDemoOnStartup = !backend.loadDemoOnStartup
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("When off, PipMark launches with a blank document.")
                    color: root.themeColors.fgDim
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: root.themeColors.border
                }

                // --- Updates section ---
                Text {
                    text: qsTr("UPDATES")
                    color: root.themeColors.accent
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.2
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Check for updates on startup")
                        color: root.themeColors.fg
                        font.family: root.fontFamily
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }

                    PipButton {
                        objectName: "autoUpdateToggleButton"
                        text: backend.autoUpdateCheckEnabled ? qsTr("ON") : qsTr("OFF")
                        active: backend.autoUpdateCheckEnabled
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.autoUpdateCheckEnabled = !backend.autoUpdateCheckEnabled
                    }
                }

                Text {
                    objectName: "updateStatusLabel"
                    Layout.fillWidth: true
                    text: {
                        const um = backend.updateManager
                        let line = um.statusMessage
                        if (um.available && um.currentCommit !== "")
                            line = "v" + backend.version + " (" + um.currentCommit + ") — " + line
                        return line
                    }
                    color: backend.updateManager.statusIsError
                           ? root.themeColors.error
                           : (backend.updateManager.updateAvailable || backend.updateManager.restartRequired
                              ? root.themeColors.accent
                              : root.themeColors.fgDim)
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    wrapMode: Text.Wrap
                }

                Text {
                    visible: backend.updateManager.latestSummary !== ""
                    Layout.fillWidth: true
                    text: qsTr("Latest: %1").arg(backend.updateManager.latestSummary)
                    color: root.themeColors.fg
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    PipButton {
                        objectName: "checkUpdatesButton"
                        text: backend.updateManager.checking ? qsTr("CHECKING...") : qsTr("CHECK NOW")
                        enabled: backend.updateManager.available
                                 && !backend.updateManager.checking
                                 && !backend.updateManager.updating
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.updateManager.checkForUpdates(false)
                    }

                    PipButton {
                        objectName: "applyUpdateButton"
                        visible: backend.updateManager.updateAvailable && !backend.updateManager.restartRequired
                        text: backend.updateManager.updating ? qsTr("UPDATING...") : qsTr("UPDATE NOW")
                        enabled: backend.updateManager.canApplyUpdate
                        fgColor: root.themeColors.accentFg
                        bgColor: root.themeColors.accent
                        activeBg: root.themeColors.fgBright
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.accent
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.updateManager.applyUpdate()
                    }

                    PipButton {
                        objectName: "restartUpdateButton"
                        visible: backend.updateManager.restartRequired
                        text: qsTr("RESTART")
                        fgColor: root.themeColors.accentFg
                        bgColor: root.themeColors.accent
                        activeBg: root.themeColors.fgBright
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.accent
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            root.close()
                            root.restartRequested()
                        }
                    }

                    Item { Layout.fillWidth: true }
                }

                Text {
                    visible: backend.updateManager.available
                    Layout.fillWidth: true
                    text: qsTr("Source: %1").arg(backend.updateManager.sourceDir)
                    color: root.themeColors.fgDim
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    elide: Text.ElideMiddle
                }
                }
                }

                ScrollBar {
                    id: settingsScrollBar
                    orientation: Qt.Vertical
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.right: parent.right
                    anchors.rightMargin: 6
                    anchors.topMargin: 8
                    anchors.bottomMargin: 8
                    width: 6
                    visible: settingsFlick.contentHeight > settingsFlick.height + 1
                    policy: ScrollBar.AlwaysOn
                    size: settingsFlick.visibleArea.heightRatio
                    position: settingsFlick.visibleArea.yPosition
                    onPositionChanged: {
                        if (pressed) {
                            const maxScroll = Math.max(0, settingsFlick.contentHeight - settingsFlick.height)
                            settingsFlick.contentY = Math.max(0, Math.min(maxScroll, position * settingsFlick.contentHeight))
                        }
                    }
                    contentItem: Rectangle {
                        implicitWidth: 6
                        color: root.themeColors.borderBright
                        opacity: 0.72
                    }
                    background: Rectangle {
                        color: root.themeColors.codeBg
                        opacity: 0.45
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: root.themeColors.border
            }

            RowLayout {
                id: footerBar
                Layout.fillWidth: true
                Layout.preferredHeight: 42
                implicitHeight: 42
                Layout.leftMargin: 16
                Layout.rightMargin: 26

                Item { Layout.fillWidth: true }

                PipButton {
                    text: qsTr("CLOSE")
                    fgColor: root.themeColors.fgBright
                    bgColor: root.themeColors.screenBg
                    activeBg: root.themeColors.fg
                    activeFg: root.themeColors.screenBg
                    borderColor: root.themeColors.borderBright
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    onClicked: {
                        root.applyDelayText()
                        root.applyScrollSpeedText()
                        if (root.applyDefaultSaveDirText())
                            root.close()
                    }
                }
            }
        }
    }
}
