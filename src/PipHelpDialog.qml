import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Keyboard shortcuts and Markdown quick reference overlay (F1 / Ctrl+?).
Popup {
    id: root
    objectName: "helpDialog"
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

    enter: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 140; easing.type: Easing.OutCubic }
    }

    readonly property var shortcuts: [
        { key: "Right-Click",  desc: qsTr("Open Markdown icon menu at pointer") },
        { key: "Ctrl+Shift+M", desc: qsTr("Open Markdown icon menu at cursor") },
        { key: "Ctrl+1 / 2 / 3", desc: qsTr("Edit / Split / Preview mode") },
        { key: "Ctrl+N / O / S", desc: qsTr("New / Open / Save file") },
        { key: "Ctrl+Shift+J", desc: qsTr("New journal entry (entries/YYYY/MM)") },
        { key: "Ctrl+Shift+W", desc: qsTr("Location, weather & moon metadata") },
        { key: "Ctrl+Shift+O", desc: qsTr("Open folder in left nav") },
        { key: "Ctrl+Shift+E", desc: qsTr("Toggle left nav drawer") },
        { key: "Ctrl+Shift+S", desc: qsTr("Save file as...") },
        { key: "Ctrl+F",       desc: qsTr("Find in document") },
        { key: "Ctrl+B / I",   desc: qsTr("Bold / Italic selection") },
        { key: "Ctrl+Shift+X", desc: qsTr("Strikethrough selection") },
        { key: "Ctrl+`",       desc: qsTr("Inline code selection") },
        { key: "Ctrl+K",       desc: qsTr("Insert Markdown link") },
        { key: "Ctrl+V / Super+V", desc: qsTr("Paste or drop image into Assets") },
        { key: "Ctrl+Z / Shift+Z", desc: qsTr("Undo / Redo edit") },
        { key: "Ctrl+Shift+P", desc: qsTr("Cycle phosphor palette") },
        { key: "Ctrl+Shift+L", desc: qsTr("Toggle CRT scanlines") },
        { key: "Ctrl+,",       desc: qsTr("Open system settings") },
        { key: "Ctrl+Shift+G", desc: qsTr("Toggle spell & grammar panel") },
        { key: "Ctrl+Shift+D", desc: qsTr("Open user dictionary") },
        { key: "Ctrl+ / - / 0", desc: qsTr("Zoom text size") },
        { key: "F1 / Ctrl+?",  desc: qsTr("Show or hide this help") },
        { key: "Ctrl+Q",       desc: qsTr("Quit PipMark") }
    ]

    background: Rectangle {
        color: root.themeColors.surfaceBg
        border.color: root.themeColors.borderBright
        border.width: 2
        radius: Math.min(4, root.cornerRadius)
    }

    contentItem: Item {
        implicitWidth: 460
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
                        text: qsTr("[ PIP-MARK 3000 // COMMAND INDEX ]")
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
                Layout.margins: 14
                spacing: 6

                Repeater {
                    model: root.shortcuts
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 12

                        Rectangle {
                            Layout.preferredWidth: 138
                            Layout.preferredHeight: 22
                            color: root.themeColors.codeBg
                            border.color: root.themeColors.border
                            border.width: 1

                            Text {
                                anchors.centerIn: parent
                                text: modelData.key
                                color: root.themeColors.accent
                                font.family: root.fontFamily
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.desc
                            color: root.themeColors.fg
                            font.family: root.fontFamily
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    Layout.topMargin: 6
                    color: root.themeColors.border
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 4

                    Text {
                        text: qsTr("Double-click the split divider to reset 50/50.")
                        color: root.themeColors.fgDim
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        Layout.fillWidth: true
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
