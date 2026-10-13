import QtQuick

Text {
    id: reaction
    property string emoji: "👍"
    text: emoji
    font.pixelSize: 48

    YAnimator on y {
        to: reaction.y - 300
        duration: 1800
        easing.type: Easing.OutQuad
    }

    OpacityAnimator on opacity {
        to: 0.0
        duration: 1800
        easing.type: Easing.InQuad
    }

    Component.onCompleted: {
        destroy(2000)
    }
}
