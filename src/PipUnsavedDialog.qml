import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Confirmation dialog before discarding unsaved edits. Escape and clicking
// outside always cancel so no work is ever lost accidentally.
Popup {
    id: root
    objectName: "unsavedDialog"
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
    property string fileName: ""
    property bool rightToLeft: false

    enter: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 140; easing.type: Easing.OutCubic }
    }

    signal saveRequested()
    signal discardRequested()
    signal cancelRequested()

    background: Rectangle {
        color: root.themeColors.surfaceBg
        border.color: root.themeColors.accent
        border.width: 2
        radius: Math.min(4, root.cornerRadius)
    }

    contentItem: Item {
        implicitWidth: 400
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
                Layout.preferredHeight: 28
                color: root.themeColors.accent

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    text: qsTr("[ WARNING // UNSAVED DATA ]")
                    color: root.themeColors.accentFg
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 16
                spacing: 14

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Save changes to \"%1\" before continuing?").arg(root.fileName)
                    color: root.themeColors.fgBright
                    font.family: root.fontFamily
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Item { Layout.fillWidth: true }

                    PipButton {
                        text: qsTr("CANCEL")
                        fgColor: root.themeColors.fg
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.border
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            root.close()
                            root.cancelRequested()
                        }
                    }

                    PipButton {
                        text: qsTr("DISCARD")
                        fgColor: root.themeColors.accent
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.accent
                        activeFg: root.themeColors.accentFg
                        borderColor: root.themeColors.accent
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            root.close()
                            root.discardRequested()
                        }
                    }

                    PipButton {
                        text: qsTr("SAVE")
                        active: true
                        fgColor: root.themeColors.screenBg
                        bgColor: root.themeColors.fg
                        activeBg: root.themeColors.fgBright
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.fgBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            root.close()
                            root.saveRequested()
                        }
                    }
                }
            }
        }
    }
}
