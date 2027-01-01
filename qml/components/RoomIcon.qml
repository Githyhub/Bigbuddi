import QtQuick

Canvas {
    id: root
    property string kind: "more"
    property color strokeColor: "white"
    property bool slashed: false
    implicitWidth: 32
    implicitHeight: 32
    onKindChanged: requestPaint()
    onStrokeColorChanged: requestPaint()
    onSlashedChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        var c = getContext("2d")
        c.reset()
        c.scale(width / 36, height / 36)
        c.strokeStyle = strokeColor.toString()
        c.fillStyle = strokeColor.toString()
        c.lineWidth = 2
        c.lineCap = "round"; c.lineJoin = "round"
        c.beginPath()
        switch (kind) {
        case "audio":
            c.moveTo(13,17); c.lineTo(13,9); c.bezierCurveTo(13,2,23,2,23,9)
            c.lineTo(23,17); c.bezierCurveTo(23,24,13,24,13,17)
            c.moveTo(8,16); c.bezierCurveTo(8,31,28,31,28,16)
            c.moveTo(18,27); c.lineTo(18,33); c.moveTo(12,33); c.lineTo(24,33); break
        case "video":
            c.roundedRect(3,9,21,19,3,3); c.moveTo(24,15); c.lineTo(33,10)
            c.lineTo(33,27); c.lineTo(24,22); break
        case "videoOff":
            c.moveTo(7,10); c.lineTo(11,10); c.lineTo(14,5); c.lineTo(24,5)
            c.lineTo(27,10); c.lineTo(30,10); c.quadraticCurveTo(33,10,33,13)
            c.lineTo(33,28); c.quadraticCurveTo(33,31,30,31); c.lineTo(6,31)
            c.quadraticCurveTo(3,31,3,28); c.lineTo(3,14)
            c.moveTo(24,20); c.arc(18,20,6,0,Math.PI * 2)
            c.moveTo(2,3); c.lineTo(34,35); break
        case "join":
            c.roundedRect(3,3,30,30,6,6); c.moveTo(18,9); c.lineTo(18,27)
            c.moveTo(9,18); c.lineTo(27,18); break
        case "view":
            c.roundedRect(4,6,28,22,2,2)
            c.moveTo(18,28); c.lineTo(18,33); c.moveTo(11,33); c.lineTo(25,33); break
        case "displays":
            c.roundedRect(8,6,25,22,2,2); c.moveTo(3,10); c.lineTo(3,24)
            c.moveTo(20,28); c.lineTo(20,33); c.moveTo(13,33); c.lineTo(27,33); break
        case "react":
            c.moveTo(18,31); c.bezierCurveTo(-9,12,9,-1,18,10)
            c.bezierCurveTo(29,-1,43,12,18,31); break
        case "chat":
            c.roundedRect(4,5,28,22,4,4); c.moveTo(8,27); c.lineTo(8,33); c.lineTo(16,27); break
        case "captions":
            c.roundedRect(2,6,32,24,4,4); c.moveTo(15,12); c.bezierCurveTo(5,8,5,28,15,23)
            c.moveTo(29,12); c.bezierCurveTo(19,8,19,28,29,23); break
        case "share":
            c.roundedRect(3,6,30,26,3,3); c.moveTo(18,26); c.lineTo(18,11)
            c.moveTo(11,18); c.lineTo(18,11); c.lineTo(25,18); break
        case "host": case "shield":
            c.moveTo(18,3); c.lineTo(31,7); c.lineTo(30,18)
            c.quadraticCurveTo(28,28,18,34); c.quadraticCurveTo(8,28,6,18)
            c.lineTo(5,7); c.closePath(); c.moveTo(12,17); c.lineTo(17,22); c.lineTo(25,13); break
        case "participants":
            c.arc(13,10,4.5,0,Math.PI*2); c.moveTo(31,12); c.arc(27,12,4,0,Math.PI*2)
            c.moveTo(3,31); c.lineTo(3,25); c.bezierCurveTo(3,17,23,17,23,25); c.lineTo(23,31)
            c.moveTo(25,21); c.bezierCurveTo(33,20,34,24,34,30); break
        case "end":
            c.moveTo(20,11); c.lineTo(20,8); c.quadraticCurveTo(20,6,18,6)
            c.lineTo(8,6); c.quadraticCurveTo(6,6,6,8); c.lineTo(6,28)
            c.quadraticCurveTo(6,30,8,30); c.lineTo(18,30)
            c.quadraticCurveTo(20,30,20,28); c.lineTo(20,25)
            c.moveTo(14,18); c.lineTo(31,18); c.moveTo(25,12); c.lineTo(31,18); c.lineTo(25,24); break
        case "close":
            c.arc(18,18,15,0,Math.PI*2); c.moveTo(12,12); c.lineTo(24,24)
            c.moveTo(24,12); c.lineTo(12,24); break
        case "settings": case "general":
            for (var i=0; i<24; ++i) {
                var a=i*Math.PI/12, r=(i%3===1 ? 16 : 12)
                if(i===0)c.moveTo(18+Math.cos(a)*r,18+Math.sin(a)*r)
                else c.lineTo(18+Math.cos(a)*r,18+Math.sin(a)*r)
            }
            c.closePath(); c.moveTo(23,18); c.arc(18,18,5,0,Math.PI*2); break
        case "network":
            c.arc(18,18,15,0,Math.PI*2); c.moveTo(3,18); c.lineTo(33,18)
            c.moveTo(18,3); c.lineTo(18,33)
            c.moveTo(18,3); c.bezierCurveTo(5,9,5,27,18,33)
            c.bezierCurveTo(31,27,31,9,18,3); break
        case "speaker":
            c.moveTo(3,14); c.lineTo(10,14); c.lineTo(18,7); c.lineTo(18,29)
            c.lineTo(10,22); c.lineTo(3,22); c.closePath()
            c.moveTo(24,12); c.quadraticCurveTo(30,18,24,24)
            c.moveTo(29,7); c.quadraticCurveTo(39,18,29,29); break
        case "statistics":
            c.rect(4,20,6,12); c.rect(15,5,6,27); c.rect(26,13,6,19); break
        case "info": case "help": case "about":
            c.arc(18,18,15,0,Math.PI*2); c.moveTo(18,16); c.lineTo(18,26)
            c.moveTo(18,9); c.lineTo(18,10); break
        default:
            c.arc(18,18,15,0,Math.PI*2); break
        }
        c.stroke()
        if(kind === "more") {
            for(var dot=10; dot<=26; dot+=8) {
                c.beginPath(); c.arc(dot,18,1.5,0,Math.PI*2); c.fill()
            }
        }
        if(slashed) {
            c.strokeStyle="#ff5c69"; c.lineWidth=3
            c.beginPath(); c.moveTo(3,33); c.lineTo(33,3); c.stroke()
        }
    }
}
