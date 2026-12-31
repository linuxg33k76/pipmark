import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Confirmation & commit-message dialog shown when pushing a git repository that
// has uncommitted changes. Supports committing all changes and pushing, pushing
// existing commits only, or canceling cleanly.
Popup {
    id: root
    objectName: "gitCommitDialog"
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
    property string repoName: ""
    property string branchName: ""
    property int dirtyCount: 0
    property int aheadCount: 0
    property string validationError: ""

    signal commitAndPushRequested(string message)
    signal pushOnlyRequested()

    enter: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 140; easing.type: Easing.OutCubic }
    }

    function defaultMessage() {
        const now = new Date()
        const pad = n => String(n).padStart(2, "0")
        return "Update notes "
            + now.getFullYear() + "-" + pad(now.getMonth() + 1) + "-" + pad(now.getDate())
            + " " + pad(now.getHours()) + ":" + pad(now.getMinutes())
    }

    function submitCommit() {
        const msg = messageInput.text.trim()
        if (msg === "") {
            validationError = qsTr("Enter a commit message before pushing.")
            return
        }
        validationError = ""
        root.close()
        root.commitAndPushRequested(msg)
    }

    onOpened: {
        validationError = ""
        messageInput.text = defaultMessage()
        messageInput.forceActiveFocus()
        messageInput.selectAll()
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

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 30
                color: root.themeColors.fg

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12

                    Text {
                        text: qsTr("[ GIT // COMMIT & PUSH ]")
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

            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 16
                spacing: 10

                Text {
                    Layout.fillWidth: true
                    text: qsTr("%1 (%2) has %Ln uncommitted change(s).", "", root.dirtyCount)
                              .arg(root.repoName)
                              .arg(root.branchName)
                    color: root.themeColors.fgBright
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Commit message")
                    color: root.themeColors.fg
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    font.bold: true
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
                    color: root.themeColors.screenBg
                    border.color: root.validationError !== ""
                                  ? root.themeColors.error
                                  : (messageInput.activeFocus ? root.themeColors.borderBright : root.themeColors.border)
                    border.width: 1

                    TextInput {
                        id: messageInput
                        objectName: "gitCommitMessageInput"
                        Accessible.role: Accessible.EditableText
                        Accessible.name: qsTr("Commit message")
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
                        onTextChanged: {
                            if (root.validationError !== "")
                                root.validationError = ""
                        }
                        Keys.onReturnPressed: root.submitCommit()
                    }
                }

                Text {
                    objectName: "gitCommitErrorLabel"
                    visible: root.validationError !== ""
                    Layout.fillWidth: true
                    text: root.validationError
                    color: root.themeColors.error
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    font.bold: true
                    wrapMode: Text.Wrap
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    spacing: 8

                    PipButton {
                        text: qsTr("CANCEL")
                        fgColor: root.themeColors.fgDim
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.border
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: root.close()
                    }

                    Item { Layout.fillWidth: true }

                    PipButton {
                        visible: root.aheadCount > 0
                        text: qsTr("PUSH ONLY")
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            root.close()
                            root.pushOnlyRequested()
                        }
                    }

                    PipButton {
                        objectName: "gitCommitPushButton"
                        text: qsTr("COMMIT & PUSH")
                        active: true
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.accent
                        activeFg: root.themeColors.accentFg
                        borderColor: root.themeColors.accent
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: root.submitCommit()
                    }
                }
            }
        }
    }
}
