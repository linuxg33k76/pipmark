import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// User dictionary manager dialog (Ctrl+Shift+D) for adding/removing words
// accepted as correctly spelled and permanently ignored by spell checking.
Popup {
    id: root
    objectName: "dictionaryDialog"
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
    property string errorText: ""

    enter: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 140; easing.type: Easing.OutCubic }
    }

    function addCurrentWord() {
        const w = wordInput.text.trim()
        if (w === "") {
            errorText = qsTr("Enter a word to add.")
            wordInput.forceActiveFocus()
            return
        }
        if (/\s/.test(w)) {
            errorText = qsTr("Enter a single word without spaces.")
            wordInput.forceActiveFocus()
            return
        }
        if (backend.addWordToDictionary(w)) {
            wordInput.text = ""
            errorText = ""
        } else {
            errorText = qsTr("\"%1\" is already in the dictionary.").arg(w)
        }
        wordInput.forceActiveFocus()
    }

    onOpened: {
        wordInput.text = ""
        errorText = ""
        wordInput.forceActiveFocus()
    }

    background: Rectangle {
        color: root.themeColors.surfaceBg
        border.color: root.themeColors.borderBright
        border.width: 2
        radius: Math.min(4, root.cornerRadius)
    }

    contentItem: Item {
        implicitWidth: 440
        implicitHeight: layout.implicitHeight
        LayoutMirroring.enabled: root.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            id: layout
            anchors.fill: parent
            anchors.margins: 1
            spacing: 0

            // Header bar.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 30
                color: root.themeColors.fg

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12

                    Text {
                        text: qsTr("[ PIP-MARK 3000 // USER DICTIONARY ]")
                        color: root.themeColors.screenBg
                        font.family: root.fontFamily
                        font.pixelSize: 12
                        font.bold: true
                        font.letterSpacing: 1
                        Layout.fillWidth: true
                    }

                    Text {
                        text: qsTr("%Ln words", "", backend.userDictionaryCount)
                        color: root.themeColors.screenBg
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        font.bold: true
                        opacity: 0.85
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 16
                spacing: 12

                // Add word input with explicit label above field and inline validation.
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: qsTr("Word to ignore")
                        color: root.themeColors.fgBright
                        font.family: root.fontFamily
                        font.pixelSize: 11
                        font.bold: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 28
                            color: root.themeColors.screenBg
                            border.color: root.errorText !== ""
                                          ? root.themeColors.error
                                          : (wordInput.activeFocus ? root.themeColors.borderBright : root.themeColors.border)
                            border.width: 1

                            TextInput {
                                id: wordInput
                                objectName: "dictionaryWordInput"
                                Accessible.role: Accessible.EditableText
                                Accessible.name: qsTr("Word to add to user dictionary")
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                verticalAlignment: TextInput.AlignVCenter
                                color: root.themeColors.fgBright
                                selectionColor: root.themeColors.selectionBg
                                selectedTextColor: root.themeColors.fgBright
                                font.family: root.fontFamily
                                font.pixelSize: 12
                                clip: true
                                onTextChanged: if (root.errorText !== "") root.errorText = ""
                                onAccepted: root.addCurrentWord()
                            }

                            Text {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                verticalAlignment: Text.AlignVCenter
                                visible: wordInput.text === ""
                                text: qsTr("e.g. Vault-Tec")
                                color: root.themeColors.fgDim
                                font.family: root.fontFamily
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }

                        PipButton {
                            objectName: "dictionaryAddButton"
                            text: qsTr("ADD")
                            active: true
                            fgColor: root.themeColors.screenBg
                            bgColor: root.themeColors.fg
                            activeBg: root.themeColors.fgBright
                            activeFg: root.themeColors.screenBg
                            borderColor: root.themeColors.fgBright
                            cornerRadius: root.cornerRadius
                            fontFamily: root.fontFamily
                            onClicked: root.addCurrentWord()
                        }
                    }

                    Text {
                        objectName: "dictionaryErrorLabel"
                        visible: root.errorText !== ""
                        Layout.fillWidth: true
                        text: root.errorText
                        color: root.themeColors.error
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        wrapMode: Text.Wrap
                    }
                }

                // Word list box.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 230
                    color: root.themeColors.codeBg
                    border.color: root.themeColors.border
                    border.width: 1

                    ListView {
                        id: wordList
                        objectName: "dictionaryWordList"
                        anchors.fill: parent
                        anchors.margins: 6
                        clip: true
                        spacing: 4
                        model: backend.userDictionary

                        ScrollBar.vertical: ScrollBar {
                            policy: ScrollBar.AsNeeded
                            visible: size < 1.0
                            contentItem: Rectangle {
                                implicitWidth: 5
                                color: root.themeColors.borderBright
                                opacity: 0.7
                            }
                            background: Rectangle {
                                color: root.themeColors.codeBg
                            }
                        }

                        delegate: Rectangle {
                            required property string modelData
                            width: wordList.width - 10
                            height: 32
                            color: rowMouse.containsMouse ? root.themeColors.surfaceBg : root.themeColors.screenBg
                            border.color: rowMouse.containsMouse ? root.themeColors.borderBright : root.themeColors.border
                            border.width: 1

                            MouseArea {
                                id: rowMouse
                                anchors.fill: parent
                                hoverEnabled: true
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 4
                                spacing: 8

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData
                                    color: root.themeColors.fgBright
                                    font.family: root.fontFamily
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                }

                                PipButton {
                                    objectName: "dictRemove_" + modelData
                                    text: "×"
                                    implicitHeight: 24
                                    implicitWidth: 24
                                    accessibleName: qsTr("Remove %1").arg(modelData)
                                    fgColor: root.themeColors.accent
                                    bgColor: root.themeColors.screenBg
                                    activeBg: root.themeColors.accent
                                    activeFg: root.themeColors.accentFg
                                    borderColor: root.themeColors.border
                                    cornerRadius: root.cornerRadius
                                    fontFamily: root.fontFamily
                                    toolTipText: qsTr("Remove word")
                                    onClicked: backend.removeWordFromDictionary(modelData)
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        width: parent.width - 32
                        horizontalAlignment: Text.AlignHCenter
                        visible: backend.userDictionaryCount === 0
                        text: qsTr("No saved words yet. Add custom terms above or right-click a flagged word.")
                        color: root.themeColors.fgDim
                        font.family: root.fontFamily
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }
                }

                // Footer note & close button.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Saved words are ignored across all documents.")
                        color: root.themeColors.fgDim
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        wrapMode: Text.Wrap
                    }

                    PipButton {
                        text: qsTr("CLOSE")
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: root.close()
                    }
                }
            }
        }
    }
}
