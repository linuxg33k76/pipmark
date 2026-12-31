import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Prompts the user where to create an assets folder when pasting or dropping
// an image and no assets directory exists yet.
Popup {
    id: root
    objectName: "assetsDirDialog"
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
    property string validationError: ""

    signal directoryConfirmed(string dirPath)
    signal cancelled()

    enter: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 140; easing.type: Easing.OutCubic }
    }

    function submit() {
        const raw = pathInput.text.trim()
        if (raw === "") {
            validationError = qsTr("Enter an assets folder path.")
            return
        }
        const res = backend.createAssetsDirectory(raw)
        if (res && res.ok) {
            validationError = ""
            root.close()
            root.directoryConfirmed(res.path)
            return
        }
        validationError = (res && res.error) ? res.error : qsTr("Could not create folder: %1").arg(raw)
    }

    onOpened: {
        validationError = ""
        pathInput.text = backend.baseAssetsDirectory()
        pathInput.forceActiveFocus()
        pathInput.selectAll()
    }

    Connections {
        target: backend
        function onAssetsFolderPicked(folderPath) {
            if (!root.opened)
                return
            const lower = folderPath.toLowerCase()
            if (lower.endsWith("/assets") || lower === "assets")
                pathInput.text = folderPath
            else
                pathInput.text = folderPath.replace(/\/+$/, "") + "/assets"
            root.validationError = ""
        }
    }

    background: Rectangle {
        color: root.themeColors.surfaceBg
        border.color: root.themeColors.borderBright
        border.width: 2
        radius: Math.min(4, root.cornerRadius)
    }

    contentItem: Item {
        implicitWidth: 480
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
                        text: qsTr("[ ASSETS // CREATE FOLDER ]")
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
                    text: qsTr("No assets folder was found for this image. Choose where to create it before saving.")
                    color: root.themeColors.fgBright
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Assets folder path")
                    color: root.themeColors.fg
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    font.bold: true
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        color: root.themeColors.screenBg
                        border.color: root.validationError !== ""
                                      ? root.themeColors.error
                                      : (pathInput.activeFocus ? root.themeColors.borderBright : root.themeColors.border)
                        border.width: 1

                        TextInput {
                            id: pathInput
                            objectName: "assetsDirInput"
                            Accessible.role: Accessible.EditableText
                            Accessible.name: qsTr("Assets folder path")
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
                                if (root.validationError !== "")
                                    root.validationError = ""
                            }
                            Keys.onReturnPressed: root.submit()
                        }
                    }

                    PipButton {
                        objectName: "browseAssetsDirButton"
                        text: qsTr("BROWSE")
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: backend.requestChooseAssetsDir(pathInput.text)
                    }
                }

                Text {
                    objectName: "assetsDirErrorLabel"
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
                        objectName: "cancelAssetsDirButton"
                        text: qsTr("CANCEL")
                        fgColor: root.themeColors.fgDim
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.border
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: {
                            root.close()
                            root.cancelled()
                        }
                    }

                    Item { Layout.fillWidth: true }

                    PipButton {
                        objectName: "createAssetsDirButton"
                        text: qsTr("CREATE & SAVE")
                        active: true
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.accent
                        activeFg: root.themeColors.accentFg
                        borderColor: root.themeColors.accent
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: root.submit()
                    }
                }
            }
        }
    }
}
