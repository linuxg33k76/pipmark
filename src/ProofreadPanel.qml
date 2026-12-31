import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Collapsible Pip-Boy proofreading drawer showing live spelling and grammar
// issues with one-click suggestions, session ignore, and add-to-dictionary.
Rectangle {
    id: root
    objectName: "proofreadPanel"
    required property var themeColors
    property string fontFamily: "monospace"
    property int cornerRadius: 0

    signal jumpToIssue(int start, int end)
    signal applySuggestion(int start, int end, string replacement)
    signal openDictionary()
    signal closeRequested()

    color: root.themeColors.codeBg

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 2
        color: root.themeColors.borderBright
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 2
        spacing: 0

        // Drawer header bar.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            color: root.themeColors.surfaceBg

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: root.themeColors.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 10
                spacing: 8

                Text {
                    text: qsTr("[ PROOFREAD // SP:%1 GR:%2 ]")
                              .arg(backend.spellingIssueCount)
                              .arg(backend.grammarIssueCount)
                    color: root.themeColors.fgBright
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    font.bold: true
                    font.letterSpacing: 1
                }

                Text {
                    objectName: "proofCheckingLabel"
                    visible: backend.proofChecking
                    text: qsTr("CHECKING...")
                    color: root.themeColors.warning
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    font.bold: true
                }

                Text {
                    visible: !backend.proofChecking && !backend.hunspellAvailable && backend.spellCheckEnabled
                    text: backend.dictionaryError
                    color: root.themeColors.accent
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Item {
                    visible: backend.proofChecking || backend.hunspellAvailable || !backend.spellCheckEnabled
                    Layout.fillWidth: true
                }

                PipButton {
                    text: qsTr("DICT (%1)").arg(backend.userDictionaryCount)
                    implicitHeight: 24
                    fgColor: root.themeColors.fg
                    bgColor: root.themeColors.screenBg
                    activeBg: root.themeColors.fg
                    activeFg: root.themeColors.screenBg
                    borderColor: root.themeColors.border
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    fontSize: 10
                    onClicked: root.openDictionary()
                }

                PipButton {
                    text: qsTr("RECHECK")
                    implicitHeight: 24
                    fgColor: root.themeColors.fg
                    bgColor: root.themeColors.screenBg
                    activeBg: root.themeColors.fg
                    activeFg: root.themeColors.screenBg
                    borderColor: root.themeColors.border
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    fontSize: 10
                    onClicked: backend.checkProofreadingNow()
                }

                PipButton {
                    text: "×"
                    implicitHeight: 24
                    implicitWidth: 24
                    accessibleName: qsTr("Close proofread panel")
                    fgColor: root.themeColors.fgDim
                    bgColor: root.themeColors.screenBg
                    activeBg: root.themeColors.accent
                    activeFg: root.themeColors.accentFg
                    borderColor: root.themeColors.border
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    onClicked: root.closeRequested()
                }
            }
        }

        // Issue list.
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: issueList
                anchors.fill: parent
                anchors.margins: 8
                clip: true
                spacing: 4
                model: backend.proofIssues

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                    visible: size < 1.0
                    contentItem: Rectangle {
                        implicitWidth: 6
                        color: root.themeColors.borderBright
                        opacity: 0.65
                    }
                    background: Rectangle {
                        color: root.themeColors.codeBg
                    }
                }

                delegate: Rectangle {
                    id: issueRow
                    required property var modelData
                    readonly property bool isSpell: modelData.kind === "spelling"
                    readonly property color tagColor: isSpell
                        ? root.themeColors.error
                        : root.themeColors.warning
                    width: issueList.width - 10
                    height: 36
                    color: rowHover.containsMouse ? root.themeColors.surfaceBg : root.themeColors.screenBg
                    border.color: rowHover.containsMouse ? root.themeColors.borderBright : root.themeColors.border
                    border.width: 1

                    Accessible.role: Accessible.ListItem
                    Accessible.name: issueRow.modelData.message

                    MouseArea {
                        id: rowHover
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.jumpToIssue(issueRow.modelData.start, issueRow.modelData.end)
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 6
                        spacing: 6

                        Text {
                            text: "L" + String(issueRow.modelData.line).padStart(3, "0")
                            color: root.themeColors.fgDim
                            font.family: root.fontFamily
                            font.pixelSize: 10
                            Layout.preferredWidth: 32
                        }

                        Rectangle {
                            Layout.preferredWidth: 46
                            Layout.preferredHeight: 18
                            color: "transparent"
                            border.color: issueRow.tagColor
                            border.width: 1

                            Text {
                                anchors.centerIn: parent
                                text: issueRow.isSpell ? qsTr("SPELL") : qsTr("GRAM")
                                color: issueRow.tagColor
                                font.family: root.fontFamily
                                font.pixelSize: 9
                                font.bold: true
                            }
                        }

                        Text {
                            text: issueRow.modelData.message
                            color: root.themeColors.fg
                            font.family: root.fontFamily
                            font.pixelSize: 10
                            elide: Text.ElideRight
                            Layout.preferredWidth: 210
                        }

                        // Up to 3 inline suggestion chips.
                        RowLayout {
                            spacing: 4
                            Layout.fillWidth: true

                            Repeater {
                                model: (issueRow.modelData.suggestions || []).slice(0, 3)
                                delegate: PipButton {
                                    required property string modelData
                                    text: modelData
                                    implicitHeight: 24
                                    fgColor: root.themeColors.fgBright
                                    bgColor: root.themeColors.codeBg
                                    activeBg: root.themeColors.fg
                                    activeFg: root.themeColors.screenBg
                                    borderColor: root.themeColors.borderBright
                                    cornerRadius: root.cornerRadius
                                    fontFamily: root.fontFamily
                                    fontSize: 10
                                    onClicked: root.applySuggestion(issueRow.modelData.start,
                                                                    issueRow.modelData.end,
                                                                    modelData)
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }

                        PipButton {
                            visible: issueRow.isSpell
                            text: qsTr("+ DICT")
                            implicitHeight: 24
                            fgColor: root.themeColors.accent
                            bgColor: root.themeColors.screenBg
                            activeBg: root.themeColors.accent
                            activeFg: root.themeColors.accentFg
                            borderColor: root.themeColors.accent
                            cornerRadius: root.cornerRadius
                            fontFamily: root.fontFamily
                            fontSize: 9
                            toolTipText: qsTr("Add word to user dictionary")
                            onClicked: backend.addWordToDictionary(issueRow.modelData.word)
                        }

                        PipButton {
                            visible: issueRow.isSpell
                            text: qsTr("IGN")
                            implicitHeight: 24
                            fgColor: root.themeColors.fgDim
                            bgColor: root.themeColors.screenBg
                            activeBg: root.themeColors.fg
                            activeFg: root.themeColors.screenBg
                            borderColor: root.themeColors.border
                            cornerRadius: root.cornerRadius
                            fontFamily: root.fontFamily
                            fontSize: 9
                            toolTipText: qsTr("Ignore for this session")
                            onClicked: backend.ignoreWordForSession(issueRow.modelData.word)
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: backend.proofIssueCount === 0
                text: backend.proofChecking
                      ? qsTr("CHECKING SPELLING & GRAMMAR...")
                      : ((!backend.spellCheckEnabled && !backend.grammarCheckEnabled)
                         ? qsTr("Spell and grammar checking are disabled.")
                         : qsTr("NO ISSUES DETECTED"))
                color: root.themeColors.fgDim
                font.family: root.fontFamily
                font.pixelSize: 11
                font.bold: true
                font.letterSpacing: 1
            }
        }
    }
}
