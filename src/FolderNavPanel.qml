import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Collapsible Left Navigation drawer showing the opened folder's file/directory
// tree plus async Git status, Pull, and Push controls for git-enabled folders
// (including nested repositories inside a container folder like ~/Journals).
Rectangle {
    id: root
    objectName: "folderNavPanel"
    color: root.themeColors.codeBg

    required property var themeColors
    property string fontFamily: "monospace"
    property int cornerRadius: 0
    property bool rightToLeft: false

    readonly property var fm: backend.folderManager
    property bool showGitBusy: false

    signal openFolderRequested()
    signal openFileRequested(string filePath)
    signal newJournalEntryRequested()
    signal journalMetaRequested()
    signal gitPushRequested()
    signal collapseRequested()

    Timer {
        id: busyDelayTimer
        interval: 300
        repeat: false
        onTriggered: root.showGitBusy = true
    }

    Connections {
        target: root.fm
        function onGitChanged() {
            if (root.fm.gitBusy) {
                if (!root.showGitBusy && !busyDelayTimer.running)
                    busyDelayTimer.start()
            } else {
                busyDelayTimer.stop()
                root.showGitBusy = false
            }
        }
    }

    // Right-edge separator line (flipped automatically under LayoutMirroring).
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 1
        color: root.themeColors.borderBright
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.rightMargin: 1
        spacing: 0

        // --- Panel Header ---
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 28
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
                anchors.leftMargin: 8
                anchors.rightMargin: 4
                spacing: 4

                Text {
                    text: qsTr("[ NAV // FILES ]")
                    color: root.themeColors.fgBright
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    font.bold: true
                    font.letterSpacing: 0.9
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                PipButton {
                    objectName: "navOpenFolderButton"
                    iconName: "openfolder"
                    implicitWidth: 24
                    implicitHeight: 24
                    toolTipText: qsTr("Open folder (Ctrl+Shift+O)")
                    fgColor: root.themeColors.fg
                    bgColor: "transparent"
                    activeBg: root.themeColors.fg
                    activeFg: root.themeColors.screenBg
                    borderColor: "transparent"
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    onClicked: root.openFolderRequested()
                }

                PipButton {
                    objectName: "navRefreshButton"
                    iconName: "refresh"
                    implicitWidth: 24
                    implicitHeight: 24
                    enabled: root.fm.hasFolder
                    toolTipText: qsTr("Refresh folder tree")
                    fgColor: root.themeColors.fg
                    bgColor: "transparent"
                    activeBg: root.themeColors.fg
                    activeFg: root.themeColors.screenBg
                    borderColor: "transparent"
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    onClicked: root.fm.refresh()
                }

                PipButton {
                    objectName: "navCollapseButton"
                    text: "×"
                    implicitWidth: 24
                    implicitHeight: 24
                    toolTipText: qsTr("Collapse left nav (Ctrl+Shift+E)")
                    fgColor: root.themeColors.fgDim
                    bgColor: "transparent"
                    activeBg: root.themeColors.accent
                    activeFg: root.themeColors.accentFg
                    borderColor: "transparent"
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    onClicked: root.collapseRequested()
                }
            }
        }

        // --- Active Root Folder Banner ---
        Rectangle {
            visible: root.fm.hasFolder
            Layout.fillWidth: true
            Layout.preferredHeight: 26
            color: root.themeColors.screenBg

            Rectangle {
                anchors.bottom: parent.bottom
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

                MdIcon {
                    Layout.preferredWidth: 13
                    Layout.preferredHeight: 13
                    iconName: "folderopen"
                    color: root.themeColors.accent
                    strokeWidth: 1.8
                }

                Text {
                    objectName: "navRootNameLabel"
                    text: root.fm.rootName.toUpperCase()
                    color: root.themeColors.accent
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    font.bold: true
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                }
            }

            HoverHandler { id: rootBannerHover }
            ToolTip.visible: rootBannerHover.hovered
            ToolTip.delay: 450
            ToolTip.text: root.fm.rootPath
        }

        // --- New Journal Entry action strip ---
        Rectangle {
            visible: root.fm.hasFolder
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            color: root.themeColors.codeBg

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: root.themeColors.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                anchors.topMargin: 5
                anchors.bottomMargin: 5
                spacing: 6

                PipButton {
                    objectName: "navNewEntryButton"
                    Layout.fillWidth: true
                    iconName: "journal"
                    text: qsTr("+ NEW ENTRY")
                    active: true
                    toolTipText: qsTr("Create new journal entry (Ctrl+Shift+J)")
                    fgColor: root.themeColors.fgBright
                    bgColor: root.themeColors.screenBg
                    activeBg: root.themeColors.accent
                    activeFg: root.themeColors.accentFg
                    borderColor: root.themeColors.accent
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    fontSize: 10
                    onClicked: root.newJournalEntryRequested()
                }

                PipButton {
                    objectName: "navJournalMetaButton"
                    iconName: "weather"
                    implicitWidth: 28
                    implicitHeight: 24
                    toolTipText: qsTr("Location, weather & moon (Ctrl+Shift+W)")
                    fgColor: root.themeColors.fgBright
                    bgColor: root.themeColors.screenBg
                    activeBg: root.themeColors.fg
                    activeFg: root.themeColors.screenBg
                    borderColor: root.themeColors.borderBright
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    onClicked: root.journalMetaRequested()
                }
            }
        }

        // --- Empty State (no folder opened yet) ---
        Item {
            visible: !root.fm.hasFolder
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - 28
                spacing: 12

                MdIcon {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    iconName: "folder"
                    color: root.themeColors.fgDim
                    strokeWidth: 1.6
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("No folder open.\nOpen a folder to browse notes and sync git repos.")
                    color: root.themeColors.fgDim
                    font.family: root.fontFamily
                    font.pixelSize: 10
                    wrapMode: Text.Wrap
                    lineHeight: 1.35
                }

                PipButton {
                    objectName: "navEmptyOpenFolderButton"
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("OPEN FOLDER")
                    active: true
                    fgColor: root.themeColors.fgBright
                    bgColor: root.themeColors.screenBg
                    activeBg: root.themeColors.accent
                    activeFg: root.themeColors.accentFg
                    borderColor: root.themeColors.accent
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    fontSize: 10
                    onClicked: root.openFolderRequested()
                }
            }
        }

        // --- File & Directory Tree ---
        Item {
            visible: root.fm.hasFolder
            Layout.fillWidth: true
            Layout.fillHeight: true

            Text {
                visible: root.fm.entries.length === 0
                anchors.centerIn: parent
                width: parent.width - 24
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Folder is empty.")
                color: root.themeColors.fgDim
                font.family: root.fontFamily
                font.pixelSize: 10
                wrapMode: Text.Wrap
            }

            ListView {
                id: treeList
                objectName: "folderTreeList"
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: treeScrollBar.left
                anchors.rightMargin: 2
                clip: true
                model: root.fm.entries
                activeFocusOnTab: true
                boundsBehavior: Flickable.StopAtBounds
                currentIndex: -1

                Accessible.role: Accessible.Tree
                Accessible.name: qsTr("Workspace file tree")

                Keys.onUpPressed: {
                    if (count > 0)
                        currentIndex = Math.max(0, currentIndex - 1)
                }
                Keys.onDownPressed: {
                    if (count > 0)
                        currentIndex = Math.min(count - 1, currentIndex + 1)
                }
                Keys.onRightPressed: {
                    if (currentIndex >= 0 && currentIndex < model.length) {
                        const item = model[currentIndex]
                        if (item.isDir && !item.isExpanded)
                            root.fm.setExpanded(item.path, true)
                    }
                }
                Keys.onLeftPressed: {
                    if (currentIndex >= 0 && currentIndex < model.length) {
                        const item = model[currentIndex]
                        if (item.isDir && item.isExpanded)
                            root.fm.setExpanded(item.path, false)
                    }
                }
                Keys.onReturnPressed: treeList.activateCurrent()
                Keys.onEnterPressed: treeList.activateCurrent()
                Keys.onSpacePressed: treeList.activateCurrent()

                function activateCurrent() {
                    if (currentIndex < 0 || currentIndex >= model.length)
                        return
                    const entry = model[currentIndex]
                    if (entry.isDir) {
                        root.fm.toggleExpanded(entry.path)
                    } else if (entry.isText) {
                        root.openFileRequested(entry.path)
                    } else if (entry.isImage) {
                        root.fm.selectGitContextForPath(entry.path)
                        backend.notifyStatus(qsTr("Image asset: %1").arg(entry.name))
                    } else {
                        root.fm.selectGitContextForPath(entry.path)
                        backend.notifyStatus(qsTr("Unsupported file type: %1").arg(entry.name), true)
                    }
                }

                delegate: Rectangle {
                    id: rowItem
                    required property int index
                    required property var modelData
                    objectName: "treeRow_" + modelData.name
                    width: treeList.width
                    height: 26
                    color: rowItem.modelData.isActive
                           ? root.themeColors.selectionBg
                           : ((rowMouse.containsMouse || (treeList.activeFocus && treeList.currentIndex === rowItem.index))
                              ? root.themeColors.surfaceBg
                              : "transparent")

                    Accessible.role: Accessible.TreeItem
                    Accessible.name: (rowItem.modelData.isDir ? qsTr("Folder ") : "") + rowItem.modelData.name

                    // Active file phosphor accent marker.
                    Rectangle {
                        visible: rowItem.modelData.isActive
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 2
                        color: root.themeColors.accent
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 6 + Math.min(rowItem.modelData.depth, 6) * 12
                        anchors.rightMargin: 6
                        spacing: 5

                        MdIcon {
                            visible: rowItem.modelData.isDir
                            Layout.preferredWidth: 11
                            Layout.preferredHeight: 11
                            iconName: rowItem.modelData.isExpanded ? "chevrondown" : "chevronright"
                            color: root.themeColors.fgDim
                            strokeWidth: 2
                        }

                        Item {
                            visible: !rowItem.modelData.isDir
                            Layout.preferredWidth: 11
                            Layout.preferredHeight: 11
                        }

                        MdIcon {
                            Layout.preferredWidth: 14
                            Layout.preferredHeight: 14
                            iconName: rowItem.modelData.isDir
                                      ? (rowItem.modelData.isExpanded ? "folderopen" : "folder")
                                      : (rowItem.modelData.isImage ? "image" : "file")
                            color: rowItem.modelData.isActive
                                   ? root.themeColors.fgBright
                                   : (rowItem.modelData.isDir
                                      ? (rowItem.modelData.isGitRepo ? root.themeColors.accent : root.themeColors.fgBright)
                                      : (rowItem.modelData.isMarkdown ? root.themeColors.fg : root.themeColors.fgDim))
                            strokeWidth: 1.7
                        }

                        Text {
                            Layout.fillWidth: true
                            text: rowItem.modelData.name
                            color: rowItem.modelData.isActive
                                   ? root.themeColors.fgBright
                                   : (rowItem.modelData.isDir
                                      ? root.themeColors.fgBright
                                      : (rowItem.modelData.isText ? root.themeColors.fg : root.themeColors.fgDim))
                            font.family: root.fontFamily
                            font.pixelSize: 11
                            font.bold: rowItem.modelData.isActive || rowItem.modelData.isDir
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            visible: rowItem.modelData.isGitRepo
                            implicitWidth: gitTagText.implicitWidth + 6
                            implicitHeight: 15
                            color: "transparent"
                            border.color: root.themeColors.accent
                            border.width: 1

                            Text {
                                id: gitTagText
                                anchors.centerIn: parent
                                text: qsTr("GIT")
                                color: root.themeColors.accent
                                font.family: root.fontFamily
                                font.pixelSize: 8
                                font.bold: true
                            }
                        }
                    }

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            treeList.currentIndex = rowItem.index
                            treeList.forceActiveFocus()
                            treeList.activateCurrent()
                        }
                    }

                    ToolTip.visible: rowMouse.containsMouse
                    ToolTip.delay: 650
                    ToolTip.text: rowItem.modelData.relativePath
                }
            }

            ScrollBar {
                id: treeScrollBar
                orientation: Qt.Vertical
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                anchors.rightMargin: 3
                anchors.topMargin: 4
                anchors.bottomMargin: 4
                width: 5
                visible: treeList.contentHeight > treeList.height + 1
                policy: ScrollBar.AlwaysOn
                size: treeList.visibleArea.heightRatio
                position: treeList.visibleArea.yPosition
                onPositionChanged: {
                    if (pressed) {
                        const maxS = Math.max(0, treeList.contentHeight - treeList.height)
                        treeList.contentY = Math.max(0, Math.min(maxS, position * treeList.contentHeight))
                    }
                }
                contentItem: Rectangle {
                    implicitWidth: 5
                    color: root.themeColors.borderBright
                    opacity: 0.7
                }
                background: Rectangle {
                    color: root.themeColors.screenBg
                    opacity: 0.4
                }
            }
        }

        // --- Truncated tree notice ---
        Text {
            visible: root.fm.hasFolder && root.fm.truncated
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.bottomMargin: 4
            text: qsTr("Tree truncated (folder is very large).")
            color: root.themeColors.warning
            font.family: root.fontFamily
            font.pixelSize: 9
            wrapMode: Text.Wrap
        }

        // --- Git Sync Card (shown when opened folder or nested child is a git repo) ---
        Rectangle {
            id: gitCard
            objectName: "navGitCard"
            visible: root.fm.hasFolder && root.fm.hasGitRepo
            Layout.fillWidth: true
            Layout.preferredHeight: gitCol.implicitHeight + 16
            color: root.themeColors.surfaceBg

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: root.themeColors.borderBright
            }

            ColumnLayout {
                id: gitCol
                anchors.fill: parent
                anchors.margins: 8
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        text: qsTr("[ GIT // %1 ]").arg(root.fm.gitRepoName.toUpperCase())
                        color: root.themeColors.accent
                        font.family: root.fontFamily
                        font.pixelSize: 9
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    PipButton {
                        iconName: "refresh"
                        implicitWidth: 24
                        implicitHeight: 24
                        enabled: !root.fm.gitBusy
                        toolTipText: qsTr("Refresh git status")
                        fgColor: root.themeColors.fgDim
                        bgColor: "transparent"
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: "transparent"
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        onClicked: root.fm.refreshGitStatus()
                    }
                }

                // Branch + status chips.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        objectName: "navGitBranchLabel"
                        text: root.fm.gitBranch !== "" ? root.fm.gitBranch : qsTr("detached")
                        color: root.themeColors.fgBright
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Text {
                        objectName: "navGitStatusBadge"
                        text: {
                            if (root.showGitBusy)
                                return root.fm.gitActionLabel
                            const parts = []
                            if (root.fm.gitDirtyCount > 0)
                                parts.push(qsTr("%1M").arg(root.fm.gitDirtyCount))
                            if (root.fm.gitAhead > 0)
                                parts.push("↑" + root.fm.gitAhead)
                            if (root.fm.gitBehind > 0)
                                parts.push("↓" + root.fm.gitBehind)
                            return parts.length > 0 ? parts.join(" ") : qsTr("CLEAN")
                        }
                        color: {
                            if (root.showGitBusy)
                                return root.themeColors.accent
                            if (root.fm.gitDirtyCount > 0 || root.fm.gitBehind > 0)
                                return root.themeColors.warning
                            if (root.fm.gitAhead > 0)
                                return root.themeColors.accent
                            return root.themeColors.success
                        }
                        font.family: root.fontFamily
                        font.pixelSize: 9
                        font.bold: true
                    }
                }

                // Pull & Push buttons.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    PipButton {
                        objectName: "navGitPullButton"
                        Layout.fillWidth: true
                        implicitHeight: 26
                        iconName: "gitpull"
                        text: qsTr("PULL")
                        enabled: root.fm.gitAvailable && !root.fm.gitBusy
                        toolTipText: qsTr("Pull latest commits (--ff-only)")
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.fg
                        activeFg: root.themeColors.screenBg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        fontSize: 10
                        onClicked: root.fm.gitPull()
                    }

                    PipButton {
                        objectName: "navGitPushButton"
                        Layout.fillWidth: true
                        implicitHeight: 26
                        iconName: "gitpush"
                        text: qsTr("PUSH")
                        enabled: root.fm.gitAvailable && !root.fm.gitBusy
                        active: root.fm.gitDirtyCount > 0 || root.fm.gitAhead > 0
                        toolTipText: root.fm.gitDirtyCount > 0
                                     ? qsTr("Commit changes and push")
                                     : qsTr("Push commits to remote")
                        fgColor: root.themeColors.fgBright
                        bgColor: root.themeColors.screenBg
                        activeBg: root.themeColors.accent
                        activeFg: root.themeColors.accentFg
                        borderColor: root.themeColors.borderBright
                        cornerRadius: root.cornerRadius
                        fontFamily: root.fontFamily
                        fontSize: 10
                        onClicked: root.gitPushRequested()
                    }
                }

                Text {
                    visible: root.fm.gitStatusMessage !== ""
                    Layout.fillWidth: true
                    text: root.fm.gitStatusMessage
                    color: root.fm.gitStatusIsError ? root.themeColors.error : root.themeColors.success
                    font.family: root.fontFamily
                    font.pixelSize: 9
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
        }
    }
}
