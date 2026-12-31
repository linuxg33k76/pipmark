import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Pip-Boy styled Journal Entry Metadata dialog (Ctrl+Shift+W) for gathering
// Location (saved places.json, Nominatim search, optional IP detect),
// Weather (Open-Meteo), offline Moon phase & illumination, Title, and Tags.
Popup {
    id: root
    objectName: "journalMetaDialog"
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

    readonly property var js: backend.journalService
    property bool showBusy: false
    property string entryId: ""
    property string entryCreated: ""
    property string entryTimezone: ""

    Timer {
        id: busyDelay
        interval: 300
        repeat: false
        onTriggered: root.showBusy = true
    }

    Connections {
        target: root.js
        function onBusyChanged() {
            if (root.js.busy) {
                if (!root.showBusy && !busyDelay.running)
                    busyDelay.start()
            } else {
                busyDelay.stop()
                root.showBusy = false
            }
        }
    }

    enter: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        enabled: !backend.reducedMotion
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 140; easing.type: Easing.OutCubic }
    }

    onOpened: {
        backend.refreshJournalPlaces()
        root.js.clearError()
        root.js.refreshMoon()
        const existing = backend.currentFrontMatterSummary()
        root.entryId = existing.id || backend.fileName.replace(/\.md$/i, "")
        root.entryCreated = existing.created || ""
        root.entryTimezone = existing.timezone || ""
        titleInput.text = existing.title || ""
        tagsInput.text = (existing.tags && existing.tags.length > 0) ? existing.tags.join(", ") : ""
        placeInput.text = ""
        if (existing.location && existing.location.latitude !== undefined)
            root.js.setManualLocation(existing.location)
        if (existing.weather && existing.weather.temperature_f !== undefined)
            root.js.setManualWeather(existing.weather)
        if (existing.moon && existing.moon.phase)
            root.js.setManualMoon(existing.moon)
        titleInput.forceActiveFocus()
    }

    function parseTagList(raw) {
        const parts = raw.split(",")
        const out = []
        for (let i = 0; i < parts.length; ++i) {
            const t = parts[i].trim().replace(/^#+/, "")
            if (t !== "")
                out.push(t)
        }
        return out
    }

    function applyToEntry() {
        const patch = {
            "id": root.entryId,
            "tags": root.parseTagList(tagsInput.text),
            "moon": root.js.currentMoon,
            "entry_source": "app"
        }
        if (root.entryCreated !== "")
            patch.created = root.entryCreated
        if (root.entryTimezone !== "")
            patch.timezone = root.entryTimezone
        if (titleInput.text.trim() !== "")
            patch.title = titleInput.text.trim()
        if (root.js.currentLocation && root.js.currentLocation.latitude !== undefined)
            patch.location = root.js.currentLocation
        if (root.js.currentWeather && root.js.currentWeather.temperature_f !== undefined)
            patch.weather = root.js.currentWeather
        backend.applyJournalMetadata(patch)
        root.close()
    }

    background: Rectangle {
        color: root.themeColors.surfaceBg
        border.color: root.themeColors.borderBright
        border.width: 2
        radius: Math.min(4, root.cornerRadius)
    }

    contentItem: Item {
        implicitWidth: 510
        implicitHeight: Math.min(headerBar.implicitHeight + bodyCol.implicitHeight + 18 + footerBar.implicitHeight,
                                 Overlay.overlay ? Math.max(300, Overlay.overlay.height - 20) : 700)
        LayoutMirroring.enabled: root.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 1
            spacing: 0

            // Header bar.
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
                        text: qsTr("[ ENTRY // LOCATION, WEATHER & MOON ]")
                        color: root.themeColors.screenBg
                        font.family: root.fontFamily
                        font.pixelSize: 12
                        font.bold: true
                        font.letterSpacing: 1
                        Layout.fillWidth: true
                    }

                    Text {
                        text: root.showBusy ? root.js.busyLabel : qsTr("ESC TO CLOSE")
                        color: root.themeColors.screenBg
                        font.family: root.fontFamily
                        font.pixelSize: 10
                        font.bold: true
                        opacity: 0.85
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                Flickable {
                    id: metaFlick
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: metaScrollBar.left
                    anchors.rightMargin: 8
                    clip: true
                    contentWidth: width
                    contentHeight: bodyCol.implicitHeight + 18
                    boundsBehavior: Flickable.StopAtBounds

                    ColumnLayout {
                        id: bodyCol
                        x: 16
                        y: 9
                        width: parent.width - 20
                        spacing: 7

                        // --- Title & Tags ---
                        Text {
                            text: qsTr("ENTRY DETAILS")
                            color: root.themeColors.accent
                            font.family: root.fontFamily
                            font.pixelSize: 11
                            font.bold: true
                            font.letterSpacing: 1.2
                        }

                        Text {
                            text: qsTr("Title (optional)")
                            color: root.themeColors.fg
                            font.family: root.fontFamily
                            font.pixelSize: 11
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 28
                            color: root.themeColors.screenBg
                            border.color: titleInput.activeFocus ? root.themeColors.borderBright : root.themeColors.border
                            border.width: 1

                            TextInput {
                                id: titleInput
                                objectName: "metaTitleInput"
                                Accessible.role: Accessible.EditableText
                                Accessible.name: qsTr("Entry title")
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
                            }
                        }

                        Text {
                            text: qsTr("Tags (comma-separated)")
                            color: root.themeColors.fg
                            font.family: root.fontFamily
                            font.pixelSize: 11
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 28
                            color: root.themeColors.screenBg
                            border.color: tagsInput.activeFocus ? root.themeColors.borderBright : root.themeColors.border
                            border.width: 1

                            TextInput {
                                id: tagsInput
                                objectName: "metaTagsInput"
                                Accessible.role: Accessible.EditableText
                                Accessible.name: qsTr("Entry tags")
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
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.themeColors.border
                        }

                        // --- Location ---
                        Text {
                            text: qsTr("LOCATION")
                            color: root.themeColors.accent
                            font.family: root.fontFamily
                            font.pixelSize: 11
                            font.bold: true
                            font.letterSpacing: 1.2
                        }

                        Flow {
                            visible: root.js.savedPlaces.length > 0
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: root.js.savedPlaces
                                delegate: PipButton {
                                    required property var modelData
                                    text: modelData.name
                                    active: Boolean(root.js.currentLocation && root.js.currentLocation.name === modelData.name)
                                    fgColor: root.themeColors.fgBright
                                    bgColor: root.themeColors.screenBg
                                    activeBg: root.themeColors.accent
                                    activeFg: root.themeColors.accentFg
                                    borderColor: root.themeColors.border
                                    cornerRadius: root.cornerRadius
                                    fontFamily: root.fontFamily
                                    fontSize: 10
                                    onClicked: root.js.selectSavedPlace(modelData.key)
                                }
                            }
                        }

                        Text {
                            text: qsTr("Find place or address")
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
                                border.color: placeInput.activeFocus ? root.themeColors.borderBright : root.themeColors.border
                                border.width: 1

                                TextInput {
                                    id: placeInput
                                    objectName: "metaPlaceInput"
                                    Accessible.role: Accessible.EditableText
                                    Accessible.name: qsTr("Place or address search")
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
                                    Keys.onReturnPressed: root.js.lookupPlace(placeInput.text)
                                }
                            }

                            PipButton {
                                objectName: "metaLookupPlaceButton"
                                text: qsTr("LOOKUP")
                                enabled: !root.js.busy
                                fgColor: root.themeColors.fgBright
                                bgColor: root.themeColors.screenBg
                                activeBg: root.themeColors.fg
                                activeFg: root.themeColors.screenBg
                                borderColor: root.themeColors.borderBright
                                cornerRadius: root.cornerRadius
                                fontFamily: root.fontFamily
                                onClicked: root.js.lookupPlace(placeInput.text)
                            }

                            PipButton {
                                objectName: "metaAutoLocationButton"
                                text: qsTr("AUTO")
                                enabled: !root.js.busy
                                toolTipText: qsTr("Detect approximate location from IP")
                                fgColor: root.themeColors.fg
                                bgColor: root.themeColors.screenBg
                                activeBg: root.themeColors.accent
                                activeFg: root.themeColors.accentFg
                                borderColor: root.themeColors.border
                                cornerRadius: root.cornerRadius
                                fontFamily: root.fontFamily
                                onClicked: root.js.detectLocationByIp()
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: locReadout.implicitHeight + 12
                            color: root.themeColors.codeBg
                            border.color: root.themeColors.border
                            border.width: 1

                            Text {
                                id: locReadout
                                objectName: "metaLocationReadout"
                                anchors.fill: parent
                                anchors.margins: 6
                                wrapMode: Text.Wrap
                                font.family: root.fontFamily
                                font.pixelSize: 10
                                color: (root.js.currentLocation && root.js.currentLocation.latitude !== undefined)
                                       ? root.themeColors.fgBright
                                       : root.themeColors.fgDim
                                text: {
                                    const loc = root.js.currentLocation
                                    if (!loc || loc.latitude === undefined)
                                        return qsTr("No location selected.")
                                    const line1 = loc.name + (loc.city && loc.region ? (" — " + loc.city + ", " + loc.region) : "")
                                    const line2 = Number(loc.latitude).toFixed(4) + ", " + Number(loc.longitude).toFixed(4)
                                                + " [" + (loc.location_source || "default") + "]"
                                    return line1 + "\n" + line2
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.themeColors.border
                        }

                        // --- Weather & Moon ---
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: qsTr("WEATHER & MOON")
                                color: root.themeColors.accent
                                font.family: root.fontFamily
                                font.pixelSize: 11
                                font.bold: true
                                font.letterSpacing: 1.2
                                Layout.fillWidth: true
                            }

                            PipButton {
                                objectName: "metaFetchWeatherButton"
                                text: qsTr("FETCH WEATHER")
                                active: true
                                enabled: !root.js.busy && Boolean(root.js.currentLocation && root.js.currentLocation.latitude !== undefined)
                                fgColor: root.themeColors.fgBright
                                bgColor: root.themeColors.screenBg
                                activeBg: root.themeColors.accent
                                activeFg: root.themeColors.accentFg
                                borderColor: root.themeColors.accent
                                cornerRadius: root.cornerRadius
                                fontFamily: root.fontFamily
                                fontSize: 10
                                onClicked: root.js.fetchWeatherForCurrentLocation()
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: wxReadout.implicitHeight + 12
                            color: root.themeColors.codeBg
                            border.color: root.themeColors.border
                            border.width: 1

                            Text {
                                id: wxReadout
                                objectName: "metaWeatherReadout"
                                anchors.fill: parent
                                anchors.margins: 6
                                wrapMode: Text.Wrap
                                font.family: root.fontFamily
                                font.pixelSize: 10
                                color: root.themeColors.fgBright
                                text: {
                                    const wx = root.js.currentWeather
                                    const wxLine = (wx && wx.temperature_f !== undefined)
                                        ? qsTr("WX: %1°F (feels %2°F) · %3 · %4% RH · %5 mph @ %6°")
                                              .arg(Number(wx.temperature_f).toFixed(1))
                                              .arg(Number(wx.feels_like_f).toFixed(1))
                                              .arg(wx.conditions)
                                              .arg(wx.humidity_pct)
                                              .arg(Number(wx.wind_mph).toFixed(1))
                                              .arg(wx.wind_direction_deg)
                                        : qsTr("WX: Not fetched yet.")
                                    const moon = root.js.currentMoon
                                    const moonLine = (moon && moon.phase)
                                        ? qsTr("MOON: %1 · %2% illuminated")
                                              .arg(moon.phase)
                                              .arg(moon.illumination_pct)
                                        : qsTr("MOON: Unavailable")
                                    return wxLine + "\n" + moonLine
                                }
                            }
                        }

                        Text {
                            visible: root.js.lastError !== ""
                            Layout.fillWidth: true
                            text: root.js.lastError
                            color: root.themeColors.error
                            font.family: root.fontFamily
                            font.pixelSize: 10
                            font.bold: true
                            wrapMode: Text.Wrap
                        }
                    }
                }

                ScrollBar {
                    id: metaScrollBar
                    orientation: Qt.Vertical
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.right: parent.right
                    anchors.rightMargin: 6
                    anchors.topMargin: 8
                    anchors.bottomMargin: 8
                    width: 6
                    visible: metaFlick.contentHeight > metaFlick.height + 1
                    policy: ScrollBar.AlwaysOn
                    size: metaFlick.visibleArea.heightRatio
                    position: metaFlick.visibleArea.yPosition
                    onPositionChanged: {
                        if (pressed) {
                            const maxScroll = Math.max(0, metaFlick.contentHeight - metaFlick.height)
                            metaFlick.contentY = Math.max(0, Math.min(maxScroll, position * metaFlick.contentHeight))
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
                Layout.preferredHeight: 44
                implicitHeight: 44
                Layout.leftMargin: 16
                Layout.rightMargin: 24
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
                    objectName: "metaApplyButton"
                    text: qsTr("APPLY TO ENTRY")
                    active: true
                    fgColor: root.themeColors.fgBright
                    bgColor: root.themeColors.screenBg
                    activeBg: root.themeColors.accent
                    activeFg: root.themeColors.accentFg
                    borderColor: root.themeColors.accent
                    cornerRadius: root.cornerRadius
                    fontFamily: root.fontFamily
                    onClicked: root.applyToEntry()
                }
            }
        }
    }
}
