import QtQuick
import QtQuick.Controls

// Compact Pip-Boy terminal action button with optional custom vector icon,
// keyboard Tab focus ring, pressed/disabled states, and accessible naming.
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
    property string accessibleName: ""

    signal clicked()

    activeFocusOnTab: enabled
    Accessible.role: Accessible.Button
    Accessible.name: root.accessibleName !== ""
                     ? root.accessibleName
                     : (root.text !== "" ? root.text : root.toolTipText)
    Accessible.onPressAction: if (root.enabled) root.clicked()

    readonly property bool hovered: enabled && area.containsMouse
    readonly property bool pressed: enabled && area.pressed
    readonly property bool inverted: active || hovered || pressed
    implicitWidth: Math.max(24, contentRow.implicitWidth + 14)
    implicitHeight: 26
    radius: Math.min(2, cornerRadius)
    color: inverted ? activeBg : "transparent"
    border.color: root.activeFocus ? activeBg : (inverted ? activeBg : borderColor)
    border.width: root.activeFocus ? 2 : 1
    opacity: enabled ? (pressed ? 0.85 : 1.0) : 0.42

    // Outer focus ring keeps keyboard navigation unmistakably visible.
    Rectangle {
        visible: root.activeFocus
        anchors.fill: parent
        anchors.margins: -3
        radius: Math.min(4, root.cornerRadius)
        color: "transparent"
        border.color: root.fgColor
        border.width: 1
    }

    Keys.onSpacePressed: function(event) {
        if (root.enabled) {
            event.accepted = true
            root.clicked()
        }
    }
    Keys.onReturnPressed: function(event) {
        if (root.enabled) {
            event.accepted = true
            root.clicked()
        }
    }
    Keys.onEnterPressed: function(event) {
        if (root.enabled) {
            event.accepted = true
            root.clicked()
        }
    }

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
        enabled: root.enabled
        hoverEnabled: true
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.clicked()
    }

    ToolTip.visible: root.toolTipText !== "" && area.containsMouse
    ToolTip.delay: 450
    ToolTip.text: root.toolTipText
}
