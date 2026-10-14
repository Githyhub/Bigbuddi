import QtQuick

Text {
    id: reaction
    property string emoji: "👍"
    text: emoji
    font.pixelSize: 48

    NumberAnimation on y {
        to: reaction.y - 300
        duration: 2000
        easing.type: Easing.OutQuad
    }

    NumberAnimation on opacity {
        to: 0.0
        duration: 2000
        easing.type: Easing.InQuad
    }

    Component.onCompleted: {
        destroy(2000)
    }
}
