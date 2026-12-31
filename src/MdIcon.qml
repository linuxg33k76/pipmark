import QtQuick

// Custom vector phosphor icon renderer for Markdown formatting options and
// toolbar controls. Drawing via Canvas keeps every icon razor sharp at any DPI
// and independent of system icon fonts.
Item {
    id: root
    property string iconName: "bold"
    required property color color
    property real strokeWidth: 1.75

    implicitWidth: 20
    implicitHeight: 20

    onIconNameChanged: canvas.requestPaint()
    onColorChanged: canvas.requestPaint()
    onStrokeWidthChanged: canvas.requestPaint()
    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent
        renderTarget: Canvas.FramebufferObject
        antialiasing: true

        onPaint: {
            var ctx = getContext("2d")
            var w = width
            var h = height
            ctx.clearRect(0, 0, w, h)
            if (w <= 0 || h <= 0)
                return

            var s = Math.min(w, h) / 24.0
            ctx.save()
            ctx.scale(s, s)
            ctx.strokeStyle = root.color
            ctx.fillStyle = root.color
            ctx.lineWidth = root.strokeWidth
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            function line(x1, y1, x2, y2) {
                ctx.beginPath()
                ctx.moveTo(x1, y1)
                ctx.lineTo(x2, y2)
                ctx.stroke()
            }

            function headingGlyph(digit) {
                line(3.5, 6, 3.5, 18)
                line(10.5, 6, 10.5, 18)
                line(3.5, 12, 10.5, 12)
                ctx.font = "bold 10.5px monospace"
                ctx.textBaseline = "alphabetic"
                ctx.fillText(digit, 13.5, 18.2)
            }

            switch (root.iconName) {
            case "h1":
                headingGlyph("1")
                break
            case "h2":
                headingGlyph("2")
                break
            case "h3":
                headingGlyph("3")
                break
            case "bold":
                ctx.lineWidth = root.strokeWidth + 0.65
                line(7, 5, 7, 19)
                ctx.beginPath()
                ctx.moveTo(7, 5)
                ctx.lineTo(13, 5)
                ctx.quadraticCurveTo(17.2, 5, 17.2, 8.4)
                ctx.quadraticCurveTo(17.2, 11.8, 13, 11.8)
                ctx.lineTo(7, 11.8)
                ctx.moveTo(13.5, 11.8)
                ctx.quadraticCurveTo(18.2, 11.8, 18.2, 15.4)
                ctx.quadraticCurveTo(18.2, 19, 13.5, 19)
                ctx.lineTo(7, 19)
                ctx.stroke()
                break
            case "italic":
                line(10, 5, 18, 5)
                line(6, 19, 14, 19)
                line(14, 5, 10, 19)
                break
            case "strike":
                line(4, 12, 20, 12)
                ctx.beginPath()
                ctx.moveTo(16.2, 7.6)
                ctx.quadraticCurveTo(15.2, 5, 12, 5)
                ctx.quadraticCurveTo(8.2, 5, 8.2, 8.1)
                ctx.quadraticCurveTo(8.2, 9.7, 10, 10.6)
                ctx.moveTo(14.6, 13.8)
                ctx.quadraticCurveTo(16.4, 14.8, 16.4, 16.4)
                ctx.quadraticCurveTo(16.4, 19, 12, 19)
                ctx.quadraticCurveTo(8.2, 19, 7.4, 16.2)
                ctx.stroke()
                break
            case "highlight":
                ctx.globalAlpha = 0.25
                ctx.fillRect(3.5, 14, 17, 5)
                ctx.globalAlpha = 1.0
                ctx.beginPath()
                ctx.moveTo(9, 14.5)
                ctx.lineTo(15.5, 5)
                ctx.lineTo(19, 8.5)
                ctx.lineTo(12.5, 16.5)
                ctx.lineTo(7.5, 16.5)
                ctx.closePath()
                ctx.stroke()
                line(4, 19, 20, 19)
                break
            case "code":
                ctx.beginPath()
                ctx.moveTo(8, 7)
                ctx.lineTo(3, 12)
                ctx.lineTo(8, 17)
                ctx.moveTo(16, 7)
                ctx.lineTo(21, 12)
                ctx.lineTo(16, 17)
                ctx.stroke()
                line(13.5, 5.5, 10.5, 18.5)
                break
            case "quote":
                ctx.fillRect(4.5, 7, 5, 5.2)
                ctx.beginPath()
                ctx.moveTo(9.5, 12.2)
                ctx.quadraticCurveTo(9.5, 16.8, 5.5, 18.5)
                ctx.stroke()
                ctx.fillRect(14, 7, 5, 5.2)
                ctx.beginPath()
                ctx.moveTo(19, 12.2)
                ctx.quadraticCurveTo(19, 16.8, 15, 18.5)
                ctx.stroke()
                break
            case "bullet":
                ctx.beginPath()
                ctx.arc(5.5, 6.5, 1.7, 0, Math.PI * 2)
                ctx.arc(5.5, 12, 1.7, 0, Math.PI * 2)
                ctx.arc(5.5, 17.5, 1.7, 0, Math.PI * 2)
                ctx.fill()
                line(10, 6.5, 20, 6.5)
                line(10, 12, 20, 12)
                line(10, 17.5, 20, 17.5)
                break
            case "number":
                ctx.font = "bold 7.2px monospace"
                ctx.textBaseline = "middle"
                ctx.fillText("1", 3.2, 6.6)
                ctx.fillText("2", 3.2, 12.1)
                ctx.fillText("3", 3.2, 17.6)
                line(10, 6.5, 20, 6.5)
                line(10, 12, 20, 12)
                line(10, 17.5, 20, 17.5)
                break
            case "task":
                ctx.strokeRect(3.5, 5, 6, 6)
                ctx.beginPath()
                ctx.moveTo(4.7, 8)
                ctx.lineTo(6.2, 9.5)
                ctx.lineTo(8.5, 6.5)
                ctx.stroke()
                ctx.strokeRect(3.5, 13.5, 6, 6)
                line(12.5, 8, 20.5, 8)
                line(12.5, 16.5, 20.5, 16.5)
                break
            case "codeblock":
                ctx.strokeRect(3.5, 4.5, 17, 15)
                ctx.beginPath()
                ctx.moveTo(9.5, 9.5)
                ctx.lineTo(6.5, 12)
                ctx.lineTo(9.5, 14.5)
                ctx.moveTo(14.5, 9.5)
                ctx.lineTo(17.5, 12)
                ctx.lineTo(14.5, 14.5)
                ctx.stroke()
                break
            case "rule":
                line(3.5, 12, 20.5, 12)
                ctx.fillRect(4, 6.5, 3, 1.5)
                ctx.fillRect(10.5, 6.5, 3, 1.5)
                ctx.fillRect(17, 6.5, 3, 1.5)
                ctx.fillRect(4, 16, 3, 1.5)
                ctx.fillRect(10.5, 16, 3, 1.5)
                ctx.fillRect(17, 16, 3, 1.5)
                break
            case "link":
                ctx.beginPath()
                ctx.moveTo(10, 14)
                ctx.lineTo(14, 10)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(9, 9)
                ctx.lineTo(6.5, 11.5)
                ctx.quadraticCurveTo(3.8, 14.2, 6.5, 17)
                ctx.quadraticCurveTo(9.3, 19.7, 12, 17)
                ctx.lineTo(13.5, 15.5)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(10.5, 8.5)
                ctx.lineTo(12, 7)
                ctx.quadraticCurveTo(14.7, 4.3, 17.5, 7)
                ctx.quadraticCurveTo(20.2, 9.8, 17.5, 12.5)
                ctx.lineTo(15, 15)
                ctx.stroke()
                break
            case "image":
                ctx.strokeRect(3.5, 5, 17, 14)
                ctx.beginPath()
                ctx.arc(8.2, 9.5, 1.6, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.moveTo(4, 17)
                ctx.lineTo(9.5, 12)
                ctx.lineTo(13.5, 15.5)
                ctx.lineTo(16.5, 12.5)
                ctx.lineTo(20, 16.5)
                ctx.stroke()
                break
            case "table":
                ctx.strokeRect(3.5, 4.5, 17, 15)
                line(3.5, 9.5, 20.5, 9.5)
                line(3.5, 14.5, 20.5, 14.5)
                line(9.5, 4.5, 9.5, 19.5)
                line(15, 4.5, 15, 19.5)
                break
            case "footnote":
                ctx.font = "bold 9px monospace"
                ctx.textBaseline = "alphabetic"
                ctx.fillText("T", 4, 17.5)
                ctx.font = "bold 9px monospace"
                ctx.fillText("1", 13.5, 10.5)
                line(11.5, 5, 11.5, 11.5)
                line(11.5, 5, 13, 5)
                line(19.5, 5, 19.5, 11.5)
                line(18, 5, 19.5, 5)
                line(11.5, 11.5, 13, 11.5)
                line(18, 11.5, 19.5, 11.5)
                break
            case "undo":
                ctx.beginPath()
                ctx.moveTo(8, 7)
                ctx.lineTo(4, 11)
                ctx.lineTo(8, 15)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(4, 11)
                ctx.lineTo(14.5, 11)
                ctx.quadraticCurveTo(19.5, 11, 19.5, 15.5)
                ctx.quadraticCurveTo(19.5, 18.5, 16, 18.5)
                ctx.stroke()
                break
            case "redo":
                ctx.beginPath()
                ctx.moveTo(16, 7)
                ctx.lineTo(20, 11)
                ctx.lineTo(16, 15)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(20, 11)
                ctx.lineTo(9.5, 11)
                ctx.quadraticCurveTo(4.5, 11, 4.5, 15.5)
                ctx.quadraticCurveTo(4.5, 18.5, 8, 18.5)
                ctx.stroke()
                break
            case "cut":
                ctx.beginPath()
                ctx.arc(7, 17, 2.4, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(17, 17, 2.4, 0, Math.PI * 2)
                ctx.stroke()
                line(8.8, 15.2, 17.5, 5)
                line(15.2, 15.2, 6.5, 5)
                break
            case "copy":
                ctx.strokeRect(8.5, 7.5, 11, 12.5)
                ctx.beginPath()
                ctx.moveTo(15.5, 7.5)
                ctx.lineTo(15.5, 4.5)
                ctx.lineTo(4.5, 4.5)
                ctx.lineTo(4.5, 16.5)
                ctx.lineTo(8.5, 16.5)
                ctx.stroke()
                break
            case "paste":
                ctx.strokeRect(5.5, 6, 13, 14)
                ctx.strokeRect(9, 4, 6, 3.2)
                line(8.5, 11.5, 15.5, 11.5)
                line(8.5, 15.2, 13.5, 15.2)
                break
            case "selectall":
                ctx.strokeRect(4, 4, 16, 16)
                ctx.fillRect(7.5, 7.5, 9, 2)
                ctx.fillRect(7.5, 11, 9, 2)
                ctx.fillRect(7.5, 14.5, 6, 2)
                break
            case "new":
                ctx.beginPath()
                ctx.moveTo(6, 4)
                ctx.lineTo(14, 4)
                ctx.lineTo(18.5, 8.5)
                ctx.lineTo(18.5, 20)
                ctx.lineTo(6, 20)
                ctx.closePath()
                ctx.stroke()
                line(12, 10.5, 12, 16.5)
                line(9, 13.5, 15, 13.5)
                break
            case "open":
                ctx.beginPath()
                ctx.moveTo(3.5, 7)
                ctx.lineTo(9.5, 7)
                ctx.lineTo(11.5, 9.5)
                ctx.lineTo(20.5, 9.5)
                ctx.lineTo(20.5, 18.5)
                ctx.lineTo(3.5, 18.5)
                ctx.closePath()
                ctx.stroke()
                break
            case "save":
                ctx.beginPath()
                ctx.moveTo(4.5, 4.5)
                ctx.lineTo(16.5, 4.5)
                ctx.lineTo(19.5, 7.5)
                ctx.lineTo(19.5, 19.5)
                ctx.lineTo(4.5, 19.5)
                ctx.closePath()
                ctx.stroke()
                ctx.strokeRect(8, 4.5, 7, 5)
                ctx.strokeRect(7.5, 13, 9, 6.5)
                break
            case "find":
                ctx.beginPath()
                ctx.arc(10.5, 10.5, 5.8, 0, Math.PI * 2)
                ctx.stroke()
                line(15, 15, 20, 20)
                break
            case "help":
                ctx.beginPath()
                ctx.arc(12, 12, 8.5, 0, Math.PI * 2)
                ctx.stroke()
                ctx.font = "bold 12px monospace"
                ctx.textAlign = "center"
                ctx.textBaseline = "middle"
                ctx.fillText("?", 12, 12.6)
                break
            case "settings":
                ctx.beginPath()
                ctx.arc(12, 12, 3.2, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(12, 12, 6.2, 0, Math.PI * 2)
                ctx.stroke()
                for (let i = 0; i < 8; ++i) {
                    const a = i * Math.PI / 4
                    line(12 + Math.cos(a) * 6.2, 12 + Math.sin(a) * 6.2,
                         12 + Math.cos(a) * 9.2, 12 + Math.sin(a) * 9.2)
                }
                break
            case "sidebar":
                ctx.strokeRect(3.5, 4.5, 17, 15)
                line(9.5, 4.5, 9.5, 19.5)
                line(5.5, 8.5, 7.8, 8.5)
                line(5.5, 11.5, 7.8, 11.5)
                line(5.5, 14.5, 7.8, 14.5)
                break
            case "openfolder":
                ctx.beginPath()
                ctx.moveTo(3, 6.5)
                ctx.lineTo(9, 6.5)
                ctx.lineTo(11, 8.8)
                ctx.lineTo(19, 8.8)
                ctx.lineTo(19, 11.5)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(3, 6.5)
                ctx.lineTo(3, 18.5)
                ctx.lineTo(18.5, 18.5)
                ctx.lineTo(21, 11.5)
                ctx.lineTo(5.8, 11.5)
                ctx.lineTo(3, 18.5)
                ctx.stroke()
                break
            case "folder":
                ctx.beginPath()
                ctx.moveTo(3.5, 6.5)
                ctx.lineTo(9.5, 6.5)
                ctx.lineTo(11.5, 9)
                ctx.lineTo(20.5, 9)
                ctx.lineTo(20.5, 18)
                ctx.lineTo(3.5, 18)
                ctx.closePath()
                ctx.stroke()
                break
            case "folderopen":
                ctx.beginPath()
                ctx.moveTo(3.5, 6.5)
                ctx.lineTo(9.5, 6.5)
                ctx.lineTo(11.5, 9)
                ctx.lineTo(19.5, 9)
                ctx.lineTo(19.5, 11.5)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(3.5, 6.5)
                ctx.lineTo(3.5, 18)
                ctx.lineTo(19, 18)
                ctx.lineTo(21, 11.5)
                ctx.lineTo(6, 11.5)
                ctx.lineTo(3.5, 18)
                ctx.stroke()
                break
            case "file":
                ctx.beginPath()
                ctx.moveTo(6, 4)
                ctx.lineTo(14, 4)
                ctx.lineTo(18, 8)
                ctx.lineTo(18, 20)
                ctx.lineTo(6, 20)
                ctx.closePath()
                ctx.stroke()
                line(14, 4, 14, 8)
                line(14, 8, 18, 8)
                break
            case "refresh":
                ctx.beginPath()
                ctx.arc(12, 12, 6.5, -Math.PI * 0.3, Math.PI * 1.45)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(15, 4.5)
                ctx.lineTo(16.8, 8.2)
                ctx.lineTo(12.8, 8.6)
                ctx.stroke()
                break
            case "gitpull":
                line(12, 4.5, 12, 15)
                ctx.beginPath()
                ctx.moveTo(7.5, 10.5)
                ctx.lineTo(12, 15.2)
                ctx.lineTo(16.5, 10.5)
                ctx.stroke()
                line(5.5, 19, 18.5, 19)
                break
            case "gitpush":
                line(12, 15.2, 12, 4.5)
                ctx.beginPath()
                ctx.moveTo(7.5, 9.2)
                ctx.lineTo(12, 4.5)
                ctx.lineTo(16.5, 9.2)
                ctx.stroke()
                line(5.5, 19, 18.5, 19)
                break
            case "chevronright":
                ctx.beginPath()
                ctx.moveTo(9, 6.5)
                ctx.lineTo(15, 12)
                ctx.lineTo(9, 17.5)
                ctx.stroke()
                break
            case "chevrondown":
                ctx.beginPath()
                ctx.moveTo(6.5, 9)
                ctx.lineTo(12, 15)
                ctx.lineTo(17.5, 9)
                ctx.stroke()
                break
            case "journal":
                ctx.strokeRect(5, 4, 14, 16)
                line(8.2, 4, 8.2, 20)
                line(13.5, 9.5, 13.5, 14.5)
                line(11, 12, 16, 12)
                break
            case "weather":
                ctx.beginPath()
                ctx.arc(15.2, 8.6, 3.6, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(9.2, 15.2, 3.2, Math.PI * 0.5, Math.PI * 1.55)
                ctx.arc(13.2, 13.2, 3.8, Math.PI * 1.05, Math.PI * 1.98)
                ctx.arc(16.8, 15.4, 2.8, Math.PI * 1.45, Math.PI * 0.5)
                ctx.closePath()
                ctx.stroke()
                break
            }

            ctx.restore()
        }
    }
}
