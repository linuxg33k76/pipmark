import QtQuick
import QtQuick.Controls

// Compact Pip-Boy terminal action button with optional custom vector icon.
Rectangle {
    id: root
    property string text: ""
    property string iconName: ""
    property bool active: false
    property color fgColor: "transparent"
    property color bgColor: "transparent"
    property color activeBg: "transparent"
    property color activeFg: "transparent"
    property color borderColor: "transparent"
    property int cornerRadius: 0
    property int fontSize: 11
    property string fontFamily: "monospace"
    property string toolTipText: ""

    signal clicked()

    readonly property bool hovered: area.containsMouse
    readonly property bool inverted: active || hovered
    implicitWidth: contentRow.implicitWidth + 14
    implicitHeight: 26
    radius: Math.min(2, cornerRadius)
    color: inverted ? activeBg : "transparent"
    border.color: inverted ? activeBg : borderColor
    border.width: 1

    Row {
        id: contentRow
        anchors.centerIn: parent
        spacing: 5

        MdIcon {
            visible: root.iconName !== ""
            width: 14
            height: 14
            iconName: root.iconName
            color: root.inverted ? root.activeFg : root.fgColor
            strokeWidth: 1.9
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            visible: root.text !== ""
            text: root.text
            color: root.inverted ? root.activeFg : root.fgColor
            font.family: root.fontFamily
            font.pixelSize: root.fontSize
            font.bold: true
            font.letterSpacing: 0.7
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }

    ToolTip.visible: root.toolTipText !== "" && area.containsMouse
    ToolTip.delay: 450
    ToolTip.text: root.toolTipText
}
