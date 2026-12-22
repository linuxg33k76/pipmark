import QtQuick

// Subtle CRT horizontal scanline overlay and soft inner vignette. Completely
// non-interactive so it never interferes with selection or scrolling.
Item {
    id: root
    property bool active: true
    property color tintColor: "#000000"
    property bool lightMode: false

    visible: active
    enabled: false

    Canvas {
        id: scanCanvas
        anchors.fill: parent
        renderTarget: Canvas.FramebufferObject
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            if (width <= 0 || height <= 0)
                return

            ctx.fillStyle = root.lightMode ? "rgba(0,0,0,0.035)" : "rgba(0,0,0,0.16)"
            for (let y = 0; y < height; y += 3) {
                ctx.fillRect(0, y, width, 1)
            }
        }
    }

    onLightModeChanged: scanCanvas.requestPaint()

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: 2
        border.color: Qt.rgba(0, 0, 0, root.lightMode ? 0.08 : 0.35)
    }
}
